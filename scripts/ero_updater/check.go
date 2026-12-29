package main

import (
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"time"
)

var (
	downloadError  = errors.New("DOWNLOAD")
	currentVersion = errors.New("CURRENT")
	network        = errors.New("NETWORK")
	signature      = errors.New("SIGNATURE")
	malformed      = errors.New("METADATA")
	denied         = errors.New("DENIED")
)

type limited struct{ until time.Time }

func (e limited) Error() string { return fmt.Sprintf("LIMIT %d", e.until.Unix()) }

func statusError(r *http.Response, now time.Time) error {
	h := r.Header
	switch r.StatusCode {
	case 200:
		return nil
	case 403, 429:
		retry := h.Get("Retry-After")
		exhausted := h.Get("X-RateLimit-Remaining") == "0"
		if r.StatusCode == 403 && retry == "" && !exhausted {
			// Secondary throttling may have neither Retry-After nor a zero remaining count.
			b, _ := io.ReadAll(io.LimitReader(r.Body, 4096))
			if !strings.Contains(strings.ToLower(string(b)), "rate limit") {
				return denied
			}
		}
		until := now.Add(time.Minute)
		if n, err := strconv.ParseUint(retry, 10, 32); err == nil {
			until = now.Add(time.Duration(n) * time.Second)
		} else if t, err := http.ParseTime(retry); err == nil && t.After(now) {
			until = t
		}
		if exhausted || r.StatusCode == 429 {
			if n, err := strconv.ParseInt(h.Get("X-RateLimit-Reset"), 10, 40); err == nil && n > now.Unix() && (retry == "" || n > until.Unix()) {
				until = time.Unix(n, 0)
			}
		}
		if !until.After(now) {
			until = now.Add(time.Minute)
		}
		return limited{until}
	case 408, 500, 502, 503, 504:
		return network
	case 401:
		return denied
	default:
		return malformed
	}
}

func checkFile(name string) string {
	d, err := os.UserCacheDir()
	if err != nil {
		return ""
	}
	d = filepath.Join(d, "EroClient")
	if os.MkdirAll(d, 0700) != nil {
		return ""
	}
	return filepath.Join(d, name)
}
func diagnostic(event string) {
	path := checkFile("updater.log")
	if path == "" {
		return
	}
	flags := os.O_APPEND
	if s, err := os.Stat(path); err == nil && s.Size() >= 65536 {
		flags = os.O_TRUNC
	}
	if f, err := os.OpenFile(path, os.O_CREATE|os.O_WRONLY|flags, 0600); err == nil {
		fmt.Fprintln(f, time.Now().UTC().Format(time.RFC3339), event)
		f.Close()
	}
}
func code(err error) string {
	switch err {
	case downloadError, currentVersion, network, signature, malformed, denied:
		return err.Error()
	}
	if l, ok := err.(limited); ok {
		return l.Error()
	}
	return "ERROR"
}

// Only idempotent metadata requests may retry. Never append a partial response.
func checkedGet(url string, limit int64, dst io.Writer, get func(string, int64, io.Writer) error, sleep func(time.Duration)) error {
	for i := 0; ; i++ {
		var buf strings.Builder
		err := get(url, limit, &buf)
		if err == nil {
			_, err = io.WriteString(dst, buf.String())
			return err
		}
		if err != network || i == 2 {
			return err
		}
		sleep(time.Second << (2 * i))
	}
}
func checkGet(url string, limit int64, dst io.Writer) error {
	return checkedGet(url, limit, dst, fetch, func(d time.Duration) {
		diagnostic("NETWORK retry in " + d.String())
		fmt.Println("RETRY")
		time.Sleep(d)
	})
}
