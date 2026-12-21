package main

import (
	"encoding/json"
	"io"
	"testing"
	"time"
)

func TestFreshAndMirror(t *testing.T) {
	now := time.Now()
	p := page{At: now, List: []release{}}
	path := t.TempDir() + "/page"
	p.save(path)
	p = loadPage(path)
	if !p.fresh(now, false) || p.fresh(now.Add(time.Hour), false) || p.fresh(now.Add(time.Minute), true) {
		t.Fatal("cache")
	}
	r := release{Tag: "v11.6.0-alpha.10", Prerelease: true}
	r.Assets = []asset{{r.name(), "sha256:aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", 42}, {r.name() + ".sig", "", 384}}
	_, _, e := secondary("11.6.0-alpha.9", func(u string, n int64, w io.Writer) error {
		if u == mirror {
			return json.NewEncoder(w).Encode(r)
		}
		_, err := w.Write(make([]byte, 384))
		return err
	})
	if e != signature {
		t.Fatal(e)
	}
}
