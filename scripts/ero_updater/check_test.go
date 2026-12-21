package main

import (
	"io"
	"net/http"
	"os"
	"strconv"
	"strings"
	"testing"
	"time"
)

func TestCheckRetries(t *testing.T) {
	for _, e := range []error{network, signature, malformed, limited{time.Unix(99, 0)}} {
		calls := 0
		var dst strings.Builder
		err := checkedGet("", 100, &dst, func(_ string, _ int64, w io.Writer) error {
			calls++
			if calls == 3 {
				io.WriteString(w, "ok")
				return nil
			}
			io.WriteString(w, "partial")
			return e
		}, func(time.Duration) {})
		if e == network {
			if err != nil || calls != 3 || dst.String() != "ok" {
				t.Fatal(e)
			}
		} else if calls != 1 || err != e || dst.Len() != 0 {
			t.Fatal(e)
		}
	}
}
func TestRateLimit(t *testing.T) {
	now := time.Unix(100, 0)
	for _, tc := range []struct {
		status                              int
		retry, remaining, reset, body, want string
	}{
		{429, "20", "", "", "", "LIMIT 120"},
		{403, "", "0", "500", "", "LIMIT 500"},
		{403, "", "", "", "secondary rate limit", "LIMIT 160"},
		{403, "", "", "", "", "DENIED"},
		{503, "", "", "", "", "NETWORK"},
	} {
		r := http.Response{StatusCode: tc.status, Header: http.Header{}, Body: io.NopCloser(strings.NewReader(tc.body))}
		r.Header.Set("Retry-After", tc.retry)
		r.Header.Set("X-RateLimit-Reset", tc.reset)
		r.Header.Set("X-RateLimit-Remaining", tc.remaining)
		if got := code(statusError(&r, now)); got != tc.want {
			t.Fatal(got, tc.want)
		}
	}
}
func TestCheckStates(t *testing.T) {
	for input, want := range map[string]error{"[]": currentVersion, "null": malformed, "[": malformed} {
		_, _, err := lookup("11.6.0-alpha.1", func(_ string, _ int64, w io.Writer) error { _, e := io.WriteString(w, input); return e })
		if err != want {
			t.Fatal(err)
		}
	}
}

func TestPersistedLimitAndLog(t *testing.T) {
	dir := t.TempDir()
	t.Setenv("LOCALAPPDATA", dir)
	t.Setenv("XDG_CACHE_HOME", dir)
	t.Setenv("HOME", dir)
	path := checkFile("github-reset")
	deadline := time.Now().Unix() + 120
	if err := os.WriteFile(path, []byte(strconv.FormatInt(deadline, 10)), 0600); err != nil {
		t.Fatal(err)
	}
	os.WriteFile(checkFile("mirror-check"), nil, 0600)
	_, _, err := latest("11.6.0-alpha.1", false)
	if l, ok := err.(limited); !ok || l.until.Unix() != deadline {
		t.Fatal(err)
	}
	log := checkFile("updater.log")
	if err := os.WriteFile(log, make([]byte, 65536), 0600); err != nil {
		t.Fatal(err)
	}
	diagnostic("NETWORK")
	if b, err := os.ReadFile(log); err != nil || len(b) > 128 || !strings.Contains(string(b), "NETWORK") {
		t.Fatal("log rotation")
	}
}
func TestMissingSignature(t *testing.T) {
	r := release{Tag: "v11.6.0-alpha.4", Prerelease: true}
	a := asset{Name: r.name(), Size: 12, Digest: "sha256:" + strings.Repeat("a", 64)}
	r.Assets = []asset{a}
	_, _, err := confirmed("11.6.0-alpha.1", []release{r}, nil)
	if err != signature {
		t.Fatal(err)
	}
}
