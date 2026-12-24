package main

import (
	"encoding/json"
	"errors"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"time"
)

var unchangedPage = errors.New("not modified")

const primary = "https://raw.githubusercontent.com/" + repo + "/updates/latest.json"

const automaticTTL = 2 * time.Minute
const manualCooldown = time.Minute

type page struct {
	LastManual time.Time
	Source     string
	Failures   int
	Retry      int64
	At         time.Time
	Tag        string
	List       []release
	SigURL     string
	Sig        []byte
}

func (p page) fresh(now time.Time, manual bool) bool {
	age := now.Sub(p.At)
	return !manual && p.List != nil && age >= 0 && age < automaticTTL
}
func loadPage(path string) (p page) {
	f, e := os.Open(path)
	if e != nil {
		return
	}
	defer f.Close()
	b, e := io.ReadAll(io.LimitReader(f, 2<<20))
	if e != nil || json.Unmarshal(b, &p) != nil {
		return page{}
	}
	return
}
func (p page) save(path string) {
	if path == "" {
		return
	}
	b, e := json.Marshal(p)
	if e != nil || len(b) > 2<<20 {
		return
	}
	f, e := os.CreateTemp(filepath.Dir(path), "release-*")
	if e != nil {
		return
	}
	defer os.Remove(f.Name())
	_, e = f.Write(b)
	if f.Close() == nil && e == nil {
		os.Rename(f.Name(), path)
	}
}

// Set only after verifying a second HTTPS static origin at release time.
const alternate = ""

func parseManifest(data string) (release, error) {
	var r release
	if json.Unmarshal([]byte(data), &r) != nil || !tagPattern.MatchString(r.Tag) || r.Draft || r.Prerelease != strings.Contains(r.Tag, "-") || len(r.Assets) != 2 {
		return release{}, malformed
	}
	var zip, sig bool
	for _, a := range r.Assets {
		if a.Name == r.name() && a.Size > 0 && a.Size <= maxZip && digestPattern.MatchString(a.Digest) {
			zip = true
		}
		if a.Name == r.name()+".sig" && a.Size == 384 {
			sig = true
		}
	}
	if !zip {
		return release{}, malformed
	}
	if !sig {
		return release{}, signature
	}
	return r, nil
}

func refresh(p *page, url string, now time.Time, manual bool) error {
	var h http.Header
	var b strings.Builder
	tag := ""
	// Keep the canonical source in the cache. GitHub's raw CDN can retain
	// the same URL for five minutes, longer than our local freshness window.
	requestURL := url + "?window=" + strconv.FormatInt(now.Unix()/int64(automaticTTL/time.Second), 10)
	if manual {
		requestURL = url + "?refresh=" + strconv.FormatInt(now.UnixNano(), 10)
	} else if p.Source == url && len(p.List) == 1 {
		tag = p.Tag
	}
	err := conditional(requestURL, 4096, &b, tag, &h)
	if err == unchangedPage && tag != "" {
		diagnostic("304")
		return nil
	}
	if err != nil {
		return err
	}
	r, err := parseManifest(b.String())
	if err != nil {
		return err
	}
	p.Source, p.Tag, p.List = url, h.Get("ETag"), []release{r}
	p.SigURL, p.Sig = "", nil
	return nil
}

func latest(current string, manual bool) (release, asset, error) {
	lock := checkFile("checking.lock")
	if lock == "" {
		return release{}, asset{}, network
	}
	if st, e := os.Stat(lock); e == nil && time.Since(st.ModTime()) > 4*time.Minute {
		os.Remove(lock)
	}
	f, e := os.OpenFile(lock, os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0600)
	if e != nil {
		return release{}, asset{}, limited{time.Now().Add(time.Minute)}
	}
	f.Close()
	defer os.Remove(lock)
	path := checkFile("static-v2.json")
	p := loadPage(path)
	now := time.Now()
	if p.Retry > now.Unix() {
		return release{}, asset{}, limited{time.Unix(p.Retry, 0)}
	}
	// A startup check (including a 304) never consumes the user's manual check.
	if manual && !now.Before(p.LastManual) && now.Sub(p.LastManual) < manualCooldown {
		return release{}, asset{}, limited{p.LastManual.Add(manualCooldown)}
	}
	fail := func(err error) (release, asset, error) {
		p.Failures = min(6, max(0, p.Failures)+1)
		p.Retry = now.Add(time.Second * (15 << (p.Failures - 1))).Unix()
		if l, ok := err.(limited); ok {
			p.Retry = max(p.Retry, l.until.Unix())
		}
		p.save(path)
		return release{}, asset{}, err
	}
	dirty := len(p.List) != 1 || !p.fresh(now, manual)
	if dirty {
		err := refresh(&p, primary, now, manual)
		if err != nil && alternate != "" && (err == network || err == denied || errors.As(err, new(limited))) {
			err = refresh(&p, alternate, now, manual)
		}
		if err != nil {
			diagnostic("MANIFEST " + code(err))
			return fail(err)
		}
		p.At = now
	} else {
		diagnostic("CACHE")
	}
	r, a, err := confirmed(current, p.List, func(url string, n int64, dst io.Writer) error {
		if url != p.SigURL || len(p.Sig) != 384 {
			var b strings.Builder
			if e := checkGet(url, n, &b); e != nil {
				diagnostic("SIGNATURE " + code(e))
				if e == malformed {
					return signature
				}
				return e
			}
			dirty = true
			p.SigURL, p.Sig = url, []byte(b.String())
		}
		_, e := dst.Write(p.Sig)
		return e
	})
	if err != nil && err != currentVersion {
		p.Sig = nil
		p.Tag = ""
		p.At = time.Time{}
		return fail(err)
	}
	if manual {
		p.LastManual = now
	}
	if dirty || p.Failures != 0 {
		p.Failures, p.Retry = 0, 0
		p.save(path)
	}
	return r, a, err
}
