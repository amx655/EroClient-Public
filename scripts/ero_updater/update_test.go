package main

import (
	"archive/zip"
	"bytes"
	"crypto"
	"crypto/rand"
	"crypto/rsa"
	"crypto/sha256"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"testing"
)

func TestRelease(t *testing.T) {
	for _, v := range []string{"v10.9.8", "v11.6.0-beta.1", "../v12.0.0", "v11.06.0", "v11.6.0"} {
		if newer(v, "11.6.0") {
			t.Fatal(v)
		}
	}
	if !newer("v11.6.0", "11.6.0-alpha.1") || !newer("v11.10.1", "11.9.7") {
		t.Fatal("version order")
	}
	r := release{Tag: "v11.7.0", Prerelease: true}
	r.Assets = []asset{{Name: r.name(), Size: 42}}
	if _, ok := r.candidate("11.6.0"); ok {
		t.Fatal("prerelease")
	}
	r.Prerelease = false
	if _, ok := r.candidate("11.6.0"); !ok {
		t.Fatal("stable")
	}
	if pin() == nil || pin().N.BitLen() != 3072 {
		t.Fatal("missing or wrong owner pin")
	}
}
func TestSignature(t *testing.T) {
	k, err := rsa.GenerateKey(rand.Reader, 3072)
	if err != nil {
		t.Fatal(err)
	}
	r := release{Tag: "v11.7.0"}
	hash := fmt.Sprintf("%x", sha256.Sum256([]byte("test archive")))
	a := asset{Name: r.name(), Digest: "sha256:" + hash}
	msg := sha256.Sum256([]byte("amx655/EroClient-Public\nv11.7.0\nEroClient-11.7.0-windows-x64.zip\n" + hash + "\n"))
	sig, err := rsa.SignPKCS1v15(rand.Reader, k, crypto.SHA256, msg[:])
	if err != nil {
		t.Fatal(err)
	}
	if verify(&k.PublicKey, r, a, hash, sig) != nil || verify(nil, r, a, hash, sig) == nil || verify(&k.PublicKey, r, a, "wrong", sig) == nil {
		t.Fatal("verification")
	}
	sig[1] ^= 1
	if verify(&k.PublicKey, r, a, hash, sig) == nil {
		t.Fatal("modified signature")
	}
}
func fixture(t *testing.T, extra string) *zip.Reader {
	var buf bytes.Buffer
	z := zip.NewWriter(&buf)
	for _, n := range []string{"EroClient.exe", "EroUpdater.exe", "bundled.sha256", "storage.cfg", "data/a.png", "data/b.png", extra} {
		w, err := z.Create("package/" + n)
		if err != nil {
			t.Fatal(err)
		}
		fmt.Fprint(w, "new")
	}
	if err := z.Close(); err != nil {
		t.Fatal(err)
	}
	v, err := zip.NewReader(bytes.NewReader(buf.Bytes()), int64(buf.Len()))
	if err != nil {
		t.Fatal(err)
	}
	return v
}
func TestUnsafe(t *testing.T) {
	for _, name := range []string{"../x", "/x", "a\\b", "x:stream", "foo./bar", "EroClient.exe"} {
		if unpack(fixture(t, name), t.TempDir()) == nil {
			t.Fatal(name)
		}
	}
}
func TestInstall(t *testing.T) {
	for _, fail := range []bool{false, true} {
		root, stage := t.TempDir(), t.TempDir()
		if err := unpack(fixture(t, "extra.txt"), filepath.Join(stage, "new")); err != nil {
			t.Fatal(err)
		}
		if err := os.Mkdir(filepath.Join(root, "data"), 0700); err != nil {
			t.Fatal(err)
		}
		for _, f := range []string{"EroClient.exe", "EroUpdater.exe", "storage.cfg", "binds.cfg", "data/a.png", "data/b.png"} {
			if err := os.WriteFile(filepath.Join(root, f), []byte("old"), 0600); err != nil {
				t.Fatal(err)
			}
		}
		manifest := fmt.Sprintf("%x  data/a.png\n%x  data/b.png\n", sha256.Sum256([]byte("old")), sha256.Sum256([]byte("different")))
		if err := os.WriteFile(filepath.Join(root, "bundled.sha256"), []byte(manifest), 0600); err != nil {
			t.Fatal(err)
		}
		err := install(root, stage, func() error {
			if fail {
				return invalid
			}
			return nil
		})
		if (err != nil) != fail {
			t.Fatal(err)
		}
		check := func(f, expected string) {
			b, e := os.ReadFile(f)
			if e != nil || string(b) != expected {
				t.Fatal(f, e)
			}
		}
		for _, f := range []string{"binds.cfg", "storage.cfg", "data/b.png"} {
			check(filepath.Join(root, f), "old")
		}
		for _, f := range []string{"EroClient.exe", "EroUpdater.exe", "data/a.png"} {
			if fail {
				check(filepath.Join(root, f), "old")
			} else {
				check(filepath.Join(root, f), "new")
				check(filepath.Join(stage, "previous", f), "old")
			}
		}
		if fail {
			if _, e := os.Stat(filepath.Join(root, "extra.txt")); !os.IsNotExist(e) {
				t.Fatal("partial update")
			}
		}
	}
}

func TestPreviewOrder(t *testing.T) {
	versions := []string{"11.6.0-alpha.1", "11.6.0-alpha.10", "11.6.0-beta.1", "11.6.0-beta.2", "11.6.0", "11.6.1-alpha.1"}
	for i, a := range versions {
		for j, b := range versions {
			if newer("v"+a, b) != (i > j) {
				t.Fatal(a, b)
			}
		}
	}
	for _, v := range []string{"v12.0.0-rc.1", "v12.0.0-beta.01", "v12.0.0-alpha.1+local", "v12.0.0-beta.0"} {
		if newer(v, versions[0]) {
			t.Fatal(v)
		}
	}
}
func TestUntrustedPreview(t *testing.T) {
	r := release{Tag: "v11.6.0-beta.1", Prerelease: true}
	a := asset{Name: r.name(), Size: 40, Digest: fmt.Sprintf("sha256:%064x", 1)}
	r.Assets = []asset{a, {Name: a.Name + ".sig", Size: 384}}
	calls := 0
	get := func(_ string, _ int64, w io.Writer) error { calls++; _, err := w.Write(make([]byte, 384)); return err }
	reject := func() {
		if _, _, err := confirmed("11.6.0-alpha.1", []release{r}, get); err == nil {
			t.Fatal("unverified offer")
		}
	}
	reject()
	r.Draft = true
	reject()
	r.Draft = false
	r.Prerelease = false
	reject()
	r.Prerelease = true
	r.Assets = r.Assets[:1]
	reject()
	if calls != 1 {
		t.Fatal(calls)
	}
}
