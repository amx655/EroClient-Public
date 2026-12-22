package main

import (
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
				if q.URL.String() != primary {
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
		switch q.URL.String() {
		case primary:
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
	got, a, e := latest(old, false)
	if e != nil || got.Tag != r.Tag || calls != 2 {
		t.Fatal(e, calls)
	}
	if _, _, e = latest(old, true); e != nil || calls != 2 {
		t.Fatal(e, calls)
	}
	path := checkFile("static-v2.json")
	p := loadPage(path)
	p.At = time.Now().Add(-time.Hour)
	p.save(path)
	if _, _, e = latest(old, false); e != nil || calls != 3 {
		t.Fatal(e, calls)
	}
	if _, _, e = latest("11.6.0-alpha.11", false); e != currentVersion {
		t.Fatal(e)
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
