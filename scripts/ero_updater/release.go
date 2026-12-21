package main

import (
	"archive/zip"
	"crypto"
	"crypto/rsa"
	"crypto/sha256"
	"crypto/x509"
	"encoding/json"
	"encoding/pem"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"
	"time"
)

const repo = "amx655/EroClient-Public"

// Pin an owner-supplied RSA public key here in a trusted build. Never trust a downloaded key.
const publicKey = `-----BEGIN PUBLIC KEY-----
MIIBojANBgkqhkiG9w0BAQEFAAOCAY8AMIIBigKCAYEAtZXccnvSNG3zhKwtuG5d
xhSX541T3PuGp2VUxzVEIqCk6NEOBSSUqz+UzG/V5PIJDloyOJZbnxBZgduN3Y10
Q9OyxhJFMiiE2FqU5t6BwhD4QUMo/Sc31kWDweKNXTPokc1fzM9tGxa3lh8pK38a
5E5OsW5V9T0TClCv2+MDu3WCS63LbsIWoDt1kCgCmdrAD8bD80hVn7QvfqBG0QLR
LrcLQbxDviHAySf8uIyKooy5Tfu9MojvM3yx5x3PY818HZO3QTWYfyiR5ERBDwzR
vHCRbbn9pFOWOpilLzBrWnDRSupkwskrLw9hwCn5TUVkPzuzhwH9Z48Nmp/CHwOH
HdRg3gsBQtoDF75gGwkiaEvd6KytLQMogucUvuPM1AjBNPxw6g9gfDfDygkxIit0
xeID2hEwwtpMy8dhDtSQx38/JXPjk9kYwTcXsANNfFeKRlKEgbZYjcjquvYvh4DG
WNx346oMz1VxqYZ0R5Q31GXjXYfNyyezyvP3rRlk5tmHAgMBAAE=
-----END PUBLIC KEY-----
`
const maxZip = 256 << 20

var invalid = errors.New("invalid update")
var tagPattern = regexp.MustCompile(`^v(0|[1-9][0-9]{0,4})\.(0|[1-9][0-9]{0,4})\.(0|[1-9][0-9]{0,4})(?:-(alpha|beta)\.([1-9][0-9]{0,5}))?$`)

type asset struct {
	Name, Digest string
	Size         int64
}
type release struct {
	Tag               string `json:"tag_name"`
	Draft, Prerelease bool
	Assets            []asset
}

func newer(tag, current string) bool {
	a, b := tagPattern.FindStringSubmatch(tag), tagPattern.FindStringSubmatch("v"+current)
	if a == nil || b == nil {
		return false
	}
	for i := 1; i <= 3; i++ {
		x, _ := strconv.Atoi(a[i])
		y, _ := strconv.Atoi(b[i])
		if x != y {
			return x > y
		}
	}
	// A final release follows both numbered preview stages.
	if a[4] != b[4] {
		return a[4] == "" || (a[4] == "beta" && b[4] == "alpha")
	}
	x, _ := strconv.Atoi(a[5])
	y, _ := strconv.Atoi(b[5])
	return x > y
}
func (r release) name() string {
	return "EroClient-" + strings.TrimPrefix(r.Tag, "v") + "-windows-x64.zip"
}
func (r release) candidate(current string) (asset, bool) {
	if !r.Draft && newer(r.Tag, current) && r.Prerelease == strings.Contains(r.Tag, "-") {
		for _, a := range r.Assets {
			if a.Name == r.name() && a.Size > 0 && a.Size <= maxZip {
				return a, true
			}
		}
	}
	return asset{}, false
}
func fetch(url string, limit int64, dst io.Writer) error {
	c := http.Client{Timeout: 3 * time.Minute, CheckRedirect: func(req *http.Request, via []*http.Request) error {
		h := req.URL.Hostname()
		if len(via) > 4 || req.URL.Scheme != "https" || !(h == "github.com" || strings.HasSuffix(h, ".githubusercontent.com")) {
			return invalid
		}
		return nil
	}}
	if limit <= 1<<20 {
		c.Timeout = 18 * time.Second
	}
	req, err := http.NewRequest("GET", url, nil)
	if err != nil {
		return err
	}
	req.Header.Set("User-Agent", "EroClient-Seamless")
	res, err := c.Do(req)
	if err != nil {
		if errors.Is(err, invalid) {
			return invalid
		}
		return network
	}
	defer res.Body.Close()
	if err := statusError(res, time.Now()); err != nil {
		return err
	}
	if res.ContentLength > limit {
		return invalid
	}
	n, err := io.Copy(dst, io.LimitReader(res.Body, limit+1))
	if err != nil {
		return network
	}
	if n > limit {
		return invalid
	}
	return nil
}

var digestPattern = regexp.MustCompile(`^sha256:[0-9a-f]{64}$`)

func confirmed(current string, releases []release, get func(string, int64, io.Writer) error) (release, asset, error) {
	reason := currentVersion
	var best release
	var zip asset
	for _, r := range releases {
		a, ok := r.candidate(current)
		if !ok {
			if !r.Draft && newer(r.Tag, current) {
				reason = malformed
			}
			continue
		}
		reason = signature
		if !digestPattern.MatchString(a.Digest) {
			reason = malformed
			continue
		}
		for _, sig := range r.Assets {
			if sig.Name == a.Name+".sig" && sig.Size == 384 {
				best, zip, current = r, a, strings.TrimPrefix(r.Tag, "v")
				break
			}
		}
	}
	// Authenticate the advertised digest before the menu offers a download.
	if best.Tag != "" {
		var sig strings.Builder
		url := "https://github.com/" + repo + "/releases/download/" + best.Tag + "/" + zip.Name + ".sig"
		if err := get(url, 1024, &sig); err != nil {
			return release{}, asset{}, err
		}
		if verify(pin(), best, zip, strings.TrimPrefix(zip.Digest, "sha256:"), []byte(sig.String())) == nil {
			return best, zip, nil
		}
		return release{}, asset{}, signature
	}
	return release{}, asset{}, reason
}

func latest(current string) (release, asset, error) {
	path := checkFile("github-reset")
	if b, err := os.ReadFile(path); err == nil && len(b) < 16 {
		if until, e := strconv.ParseInt(string(b), 10, 40); e == nil && until > time.Now().Unix() {
			return release{}, asset{}, limited{time.Unix(until, 0)}
		}
	}
	r, a, err := lookup(current, checkGet)
	if l, ok := err.(limited); ok {
		os.WriteFile(path, []byte(strconv.FormatInt(l.until.Unix(), 10)), 0600)
	}
	return r, a, err
}
func lookup(current string, get func(string, int64, io.Writer) error) (release, asset, error) {
	var list []release
	var b strings.Builder
	if err := get("https://api.github.com/repos/"+repo+"/releases?per_page=30", 1<<20, &b); err != nil {
		return release{}, asset{}, err
	}
	if json.Unmarshal([]byte(b.String()), &list) != nil || list == nil {
		return release{}, asset{}, malformed
	}
	return confirmed(current, list, get)
}
func pin() *rsa.PublicKey {
	block, _ := pem.Decode([]byte(publicKey))
	if block == nil {
		return nil
	}
	k, _ := x509.ParsePKIXPublicKey(block.Bytes)
	key, _ := k.(*rsa.PublicKey)
	if key == nil || key.N.BitLen() < 3072 {
		return nil
	}
	return key
}
func verify(key *rsa.PublicKey, r release, a asset, hash string, sig []byte) error {
	if key == nil || a.Digest != "sha256:"+hash || a.Name != r.name() {
		return invalid
	}
	msg := sha256.Sum256([]byte(repo + "\n" + r.Tag + "\n" + a.Name + "\n" + hash + "\n"))
	return rsa.VerifyPKCS1v15(key, crypto.SHA256, msg[:], sig)
}

type progress struct{ n, size, last int64 }

func (p *progress) Write(data []byte) (int, error) {
	p.n += int64(len(data))
	percent := p.n * 100 / p.size
	if percent > p.last && percent <= 100 {
		fmt.Println(percent)
		p.last = percent
	}
	return len(data), nil
}
func download(r release, a asset, stage string) error {
	key := pin()
	if key == nil {
		return invalid
	}
	url := "https://github.com/" + repo + "/releases/download/" + r.Tag + "/" + a.Name
	var sig strings.Builder
	if err := fetch(url+".sig", 1024, &sig); err != nil {
		return err
	}
	f, err := os.CreateTemp(stage, "download-")
	if err != nil {
		return err
	}
	defer os.Remove(f.Name())
	defer f.Close()
	h := sha256.New()
	p := progress{size: a.Size}
	if err = fetch(url, a.Size, io.MultiWriter(f, h, &p)); err != nil {
		return err
	}
	if p.n != a.Size {
		return invalid
	}
	fmt.Println("VERIFY")
	if err = verify(key, r, a, fmt.Sprintf("%x", h.Sum(nil)), []byte(sig.String())); err != nil {
		return signature
	}
	z, err := zip.NewReader(f, a.Size)
	if err != nil {
		return err
	}
	return unpack(z, filepath.Join(stage, "new"))
}
