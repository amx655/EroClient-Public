package main

import (
	"archive/zip"
	"crypto/sha256"
	"fmt"
	"io"
	"io/fs"
	"os"
	"path/filepath"
	"strings"
)

func unpack(z *zip.Reader, root string) error {
	if len(z.File) > 12000 {
		return invalid
	}
	var budget uint64 = 1 << 30
	prefix := ""
	for _, f := range z.File {
		dir, name, ok := strings.Cut(f.Name, "/")
		if prefix == "" {
			prefix = dir
		}
		if !ok || dir != prefix || !fs.ValidPath(f.Name) || !fs.ValidPath(name) || !f.Mode().IsRegular() || strings.ContainsAny(f.Name, "\\:") || !filepath.IsLocal(name) || f.UncompressedSize64 > budget {
			return invalid
		}
		for _, part := range strings.Split(f.Name, "/") {
			if strings.TrimRight(part, " .") != part {
				return invalid
			}
		}
		budget -= f.UncompressedSize64
		file := filepath.Join(root, filepath.FromSlash(name))
		if err := os.MkdirAll(filepath.Dir(file), 0700); err != nil {
			return err
		}
		if err := extract(f, file); err != nil {
			return err
		}
	}
	for _, name := range []string{"EroClient.exe", "EroUpdater.exe", "bundled.sha256"} {
		info, err := os.Stat(filepath.Join(root, name))
		if err != nil || !info.Mode().IsRegular() || info.Size() == 0 {
			return invalid
		}
	}
	return nil
}
func extract(f *zip.File, path string) error {
	in, err := f.Open()
	if err != nil {
		return err
	}
	defer in.Close()
	out, err := os.OpenFile(path, os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0600)
	if err != nil {
		return err
	}
	n, err := io.Copy(out, io.LimitReader(in, int64(f.UncompressedSize64)+1))
	if out.Close() != nil || err != nil || uint64(n) != f.UncompressedSize64 {
		return invalid
	}
	return nil
}

func original(root string) map[string]string {
	hashes := map[string]string{}
	f, err := os.Open(filepath.Join(root, "bundled.sha256"))
	if err != nil {
		return hashes
	}
	defer f.Close()
	data, err := io.ReadAll(io.LimitReader(f, 4<<20))
	if err != nil {
		return hashes
	}
	for _, line := range strings.Split(string(data), "\n") {
		if len(line) > 66 && line[64:66] == "  " {
			hashes[line[66:]] = line[:64]
		}
	}
	return hashes
}
func unchanged(path, digest string) bool {
	f, err := os.Open(path)
	if err != nil {
		return false
	}
	defer f.Close()
	h := sha256.New()
	_, err = io.Copy(h, f)
	return err == nil && fmt.Sprintf("%x", h.Sum(nil)) == digest
}

// A backup contains only replaced files in their original relative locations.
// Leave all other files in place, including portable profiles and user packs.
func install(root, stage string, start func() error) (result error) {
	src := filepath.Join(stage, "new")
	backup := filepath.Join(stage, "previous")
	hashes := original(root)
	type change struct{ path, old string }
	var undo []change
	defer func() {
		if result == nil {
			return
		}
		for i := len(undo) - 1; i >= 0; i-- {
			c := undo[i]
			if c.old == "" {
				os.Remove(c.path)
			} else {
				// Keep the old file even if another process prevents rollback.
				os.Rename(c.old, c.path)
			}
		}
	}()
	err := filepath.WalkDir(src, func(path string, d fs.DirEntry, err error) error {
		if err != nil {
			return err
		}
		rel, err := filepath.Rel(src, path)
		if err != nil || !filepath.IsLocal(rel) {
			return invalid
		}
		if rel == "." {
			return nil
		}
		dest := filepath.Join(root, rel)
		info, err := os.Lstat(dest)
		exists := err == nil
		if !exists && !os.IsNotExist(err) {
			return err
		}
		if exists && (info.Mode()&os.ModeSymlink != 0 || info.IsDir() != d.IsDir()) {
			return invalid
		}
		if d.IsDir() {
			if !exists {
				return os.Mkdir(dest, 0700)
			}
			return nil
		}
		old := ""
		if exists {
			if !info.Mode().IsRegular() {
				return invalid
			}
			key := filepath.ToSlash(rel)
			if strings.HasSuffix(strings.ToLower(key), ".cfg") || (strings.HasPrefix(key, "data/") && !unchanged(dest, hashes[key])) {
				return nil
			}
			old = filepath.Join(backup, rel)
			if err = os.MkdirAll(filepath.Dir(old), 0700); err != nil {
				return err
			}
			if err = os.Rename(dest, old); err != nil {
				return err
			}
		}
		undo = append(undo, change{dest, old})
		return os.Rename(path, dest)
	})
	if err != nil {
		return err
	}
	return start()
}
