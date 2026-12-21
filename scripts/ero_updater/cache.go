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

const mirror = "https://raw.githubusercontent.com/" + repo + "/updates/latest.json"

type page struct {
	At     time.Time
	Tag    string
	List   []release
	SigURL string
	Sig    []byte
}

func (p page) fresh(now time.Time, manual bool) bool {
	age := now.Sub(p.At)
	return p.List != nil && age >= 0 && (age < time.Minute || !manual && age < 30*time.Minute)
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

// The mirror only supplies candidate metadata. Both paths require the same
// release asset signature, fixed repository, version and archive checks.
func secondary(current string, get func(string, int64, io.Writer) error) (release, asset, error) {
	var b strings.Builder
	if e := get(mirror, 4096, &b); e != nil {
		return release{}, asset{}, e
	}
	var r release
	if json.Unmarshal([]byte(b.String()), &r) != nil || !tagPattern.MatchString(r.Tag) || r.Draft || !newer(r.Tag, current) {
		return release{}, asset{}, malformed
	}
	return confirmed(current, []release{r}, get)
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
	path := checkFile("releases.json")
	p := loadPage(path)
	now := time.Now()
	if !p.fresh(now, manual) {
		reset := checkFile("github-reset")
		var until int64
		if b, e := os.ReadFile(reset); e == nil {
			json.Unmarshal(b, &until)
		}
		var err error
		if until > now.Unix() {
			err = limited{time.Unix(until, 0)}
		} else {
			var h http.Header
			var b strings.Builder
			err = conditional("https://api.github.com/repos/"+repo+"/releases?per_page=30", 1<<20, &b, p.Tag, &h)
			if err == unchangedPage && p.List != nil {
				err = nil
				diagnostic("304")
			} else if err == nil {
				var list []release
				if json.Unmarshal([]byte(b.String()), &list) != nil || list == nil {
					err = malformed
				} else {
					p = page{List: list, Tag: h.Get("ETag")}
				}
			}
		}
		if err != nil {
			diagnostic("API " + code(err))
			if err == network {
				os.WriteFile(reset, []byte(strconv.FormatInt(now.Unix()+60, 10)), 0600)
			}
			if l, ok := err.(limited); ok {
				b, _ := json.Marshal(l.until.Unix())
				os.WriteFile(reset, b, 0600)
			}
			if !p.At.IsZero() && now.Sub(p.At) < time.Minute {
				return release{}, asset{}, err
			}
			retry := checkFile("mirror-check")
			if st, e := os.Stat(retry); e == nil && now.Sub(st.ModTime()) < time.Minute {
				return release{}, asset{}, err
			}
			os.WriteFile(retry, nil, 0600)
			r, a, e := secondary(current, fetch)
			if e == nil || e == signature {
				return r, a, e
			}
			return release{}, asset{}, err
		}
		p.At = now
		p.save(path)
	} else {
		diagnostic("CACHE")
	}
	return confirmed(current, p.List, func(url string, n int64, dst io.Writer) error {
		if url != p.SigURL || len(p.Sig) != 384 {
			var b strings.Builder
			if e := checkGet(url, n, &b); e != nil {
				return e
			}
			p.SigURL = url
			p.Sig = []byte(b.String())
			p.save(path)
		}
		_, e := dst.Write(p.Sig)
		return e
	})
}
