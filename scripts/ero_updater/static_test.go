package main

import (
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"strings"
	"testing"
	"time"
)

type staticTransport func(*http.Request) (*http.Response, error)

func (f staticTransport) RoundTrip(q *http.Request) (*http.Response, error) { return f(q) }
func isolated(t *testing.T) {
	dir := t.TempDir()
	for _, k := range []string{"XDG_CACHE_HOME", "LOCALAPPDATA", "HOME"} {
		t.Setenv(k, dir)
	}
	prev := http.DefaultTransport
	t.Cleanup(func() { http.DefaultTransport = prev })
}
func TestStaticErrors(t *testing.T) {
	for _, n := range []int{0, 403, 404, 429, 500, 503, 200} {
		t.Run(fmt.Sprint(n), func(t *testing.T) {
			isolated(t)
			calls := 0
			http.DefaultTransport = staticTransport(func(q *http.Request) (*http.Response, error) {
				calls++
				if !strings.HasPrefix(q.URL.String(), primary+"?window=") {
					t.Fatal(q.URL.Host)
				}
				if n == 0 {
					return nil, fmt.Errorf("offline")
				}
				return &http.Response{StatusCode: n, Header: http.Header{}, Body: io.NopCloser(strings.NewReader("{")), Request: q}, nil
			})
			_, _, e := latest("11.6.0-alpha.9", false)
			want := map[int]string{0: "NETWORK", 403: "DENIED", 404: "METADATA", 429: "LIMIT", 500: "NETWORK", 503: "NETWORK", 200: "METADATA"}
			if e == nil || !strings.HasPrefix(code(e), want[n]) {
				t.Fatal(e)
			}
			_, _, e = latest("11.6.0-alpha.9", true)
			if _, ok := e.(limited); !ok || calls != 1 {
				t.Fatal(e, calls)
			}
		})
	}
}
func TestStaticLock(t *testing.T) {
	isolated(t)
	if err := os.WriteFile(checkFile("checking.lock"), nil, 0600); err != nil {
		t.Fatal(err)
	}
	_, _, e := latest("11.6.0-alpha.9", false)
	if _, ok := e.(limited); !ok {
		t.Fatal(e)
	}
}

// Optional published fixture directory contains latest.json and its Windows ZIP and signature.
func TestPublishedStatic(t *testing.T) {
	dir := os.Getenv("ERO_FIXTURE")
	if dir == "" {
		t.Skip("no fixture")
	}
	isolated(t)
	data, err := os.ReadFile(dir + "/latest.json")
	if err != nil {
		t.Fatal(err)
	}
	r, err := parseManifest(string(data))
	if err != nil {
		t.Fatal(err)
	}
	sig, err := os.ReadFile(dir + "/" + r.name() + ".sig")
	if err != nil {
		t.Fatal(err)
	}
	calls := 0
	http.DefaultTransport = staticTransport(func(q *http.Request) (*http.Response, error) {
		calls++
		b := data
		n := 200
		h := http.Header{}
		switch strings.SplitN(q.URL.String(), "?", 2)[0] {
		case primary:
			if q.URL.Query().Has("refresh") {
				assertManual(t, q)
			}
			h.Set("ETag", "test")
			if q.Header.Get("If-None-Match") == "test" {
				n = 304
				b = nil
			}
		case "https://github.com/" + repo + "/releases/download/" + r.Tag + "/" + r.name() + ".sig":
			b = sig
		case "https://github.com/" + repo + "/releases/download/" + r.Tag + "/" + r.name():
			b = []byte("bad")
		default:
			t.Fatal(q.URL.Host)
		}
		return &http.Response{StatusCode: n, Header: h, Body: io.NopCloser(strings.NewReader(string(b))), Request: q}, nil
	})
	old := "11.6.0-alpha.9"
	previous := release{Tag: "v" + old, Prerelease: true}
	if raw, err := os.ReadFile(dir + "/old.json"); err == nil {
		previous, err = parseManifest(string(raw))
		if err != nil || !newer(r.Tag, strings.TrimPrefix(previous.Tag, "v")) {
			t.Fatal("invalid previous fixture", err)
		}
		old = strings.TrimPrefix(previous.Tag, "v")
	} else if !os.IsNotExist(err) {
		t.Fatal(err)
	}
	got, a, e := latest(old, false)
	if e != nil || got.Tag != r.Tag || calls != 2 {
		t.Fatal(e, calls)
	}
	if _, _, e = latest(old, false); e != nil || calls != 2 {
		t.Fatal(e, calls)
	}
	path := checkFile("static-v2.json")
	p := loadPage(path)
	p.At = time.Now().Add(-time.Hour)
	p.save(path)
	if _, _, e = latest(old, false); e != nil || calls != 3 {
		t.Fatal(e, calls)
	}
	if _, _, e = latest(strings.TrimPrefix(r.Tag, "v"), false); e != currentVersion {
		t.Fatal(e)
	}
	// Simulate a just-cached CURRENT response followed by publication.
	page{Source: primary, Tag: "test", At: time.Now(), List: []release{previous}}.save(path)
	if _, _, e = latest(old, false); e != currentVersion || calls != 3 {
		t.Fatal(e, calls)
	}
	got, a, e = latest(old, true)
	if e != nil || got.Tag != r.Tag || calls != 5 {
		t.Fatal("manual check missed signed release", e, calls)
	}
	if _, _, e = latest(old, true); !errors.As(e, new(limited)) || calls != 5 {
		t.Fatal("manual cooldown", e, calls)
	}
	if _, _, e = latest(old, false); e != nil || calls != 5 {
		t.Fatal("newly verified cache", e, calls)
	}
	if _, _, e = latest("99.0.0", false); e != currentVersion {
		t.Fatal("rollback", e)
	}
	a.Size = 3
	if download(r, a, t.TempDir()) != invalid {
		t.Fatal("wrong digest accepted")
	}
	p = loadPage(path)
	p.Sig[0] ^= 1
	p.save(path)
	if _, _, e = latest(old, false); e != signature {
		t.Fatal(e)
	}
}

// Model an old CDN edge answering 304 just before the owner publishes a new release.
func TestManualAfterStale304(t *testing.T) {
	isolated(t)
	path := checkFile("static-v2.json")
	old := release{Tag: "v11.6.0-alpha.21", Prerelease: true}
	page{At: time.Now().Add(-3 * time.Minute), Source: primary, Tag: "old", List: []release{old}}.save(path)
	calls := 0
	http.DefaultTransport = staticTransport(func(q *http.Request) (*http.Response, error) {
		calls++
		if !strings.HasPrefix(q.URL.String(), primary+"?") {
			t.Fatal(q.URL)
		}
		switch calls {
		case 1:
			if q.URL.Query().Get("window") == "" || q.Header.Get("If-None-Match") != "old" {
				t.Fatal(q.URL, q.Header)
			}
		case 2:
			assertManual(t, q)
		default:
			t.Fatal("unexpected request")
		}
		// An unsolicited 304 must not promote the stale page to a successful manual check.
		return &http.Response{StatusCode: 304, Header: http.Header{}, Body: http.NoBody, Request: q}, nil
	})
	if _, _, err := latest("11.6.0-alpha.21", false); err != currentVersion {
		t.Fatal(err)
	}
	before := loadPage(path)
	if _, _, err := latest("11.6.0-alpha.21", true); err != malformed || calls != 2 {
		t.Fatal(err, calls)
	}
	if after := loadPage(path); !after.At.Equal(before.At) || after.Retry == 0 {
		t.Fatal("invalid 304 renewed cache or skipped backoff")
	}
}

func assertManual(t *testing.T, q *http.Request) {
	t.Helper()
	if !strings.HasPrefix(q.URL.String(), primary+"?refresh=") || q.URL.Query().Get("refresh") == "" || q.Header.Get("If-None-Match") != "" || q.Header.Get("If-Modified-Since") != "" || !strings.Contains(q.Header.Get("Cache-Control"), "no-cache") || q.Header.Get("Pragma") != "no-cache" {
		t.Fatal(q.URL, q.Header)
	}
}

func TestManualServerDeadline(t *testing.T) {
	isolated(t)
	calls := 0
	http.DefaultTransport = staticTransport(func(q *http.Request) (*http.Response, error) {
		calls++
		assertManual(t, q)
		return &http.Response{StatusCode: 429, Header: http.Header{"Retry-After": {"600"}}, Body: http.NoBody, Request: q}, nil
	})
	for _, manual := range []bool{true, false, true} {
		_, _, err := latest("11.6.0-alpha.21", manual)
		if l, ok := err.(limited); !ok || time.Until(l.until) < 590*time.Second || calls != 1 {
			t.Fatal(err, calls)
		}
	}
}
