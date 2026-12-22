package main

import (
	"bufio"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"syscall"
)

func run() error {
	if len(os.Args) != 3 && (len(os.Args) != 4 || os.Args[3] != "manual") {
		return invalid
	}
	pid, err := strconv.ParseUint(os.Args[1], 10, 32)
	if err != nil {
		return err
	}
	parent, err := syscall.OpenProcess(syscall.SYNCHRONIZE, false, uint32(pid))
	if err != nil {
		return err
	}
	defer syscall.CloseHandle(parent)
	diagnostic("CHECK " + repo)
	r, a, err := latest(os.Args[2], len(os.Args) == 4)
	if err != nil {
		return err
	}
	if pin() == nil {
		fmt.Println("LOCK", r.Tag)
		return nil
	}
	diagnostic("OFFER " + r.Tag)
	fmt.Println("OFFER", r.Tag)
	input := bufio.NewReader(os.Stdin)
	if b, err := input.ReadByte(); err != nil || b != 'D' {
		return nil
	}
	exe, err := os.Executable()
	if err != nil {
		return err
	}
	root := filepath.Dir(exe)
	stage, err := os.MkdirTemp(filepath.Dir(root), ".ero-update-")
	if err != nil {
		return err
	}
	defer func() {
		os.RemoveAll(filepath.Join(stage, "new"))
		os.Remove(stage)
	}()
	if err = download(r, a, stage); err != nil {
		diagnostic("DOWNLOAD " + code(err))
		if err != signature {
			return downloadError
		}
		return err
	}
	fmt.Println("READY")
	if b, err := input.ReadByte(); err != nil || b != 'I' {
		return nil
	}
	if status, err := syscall.WaitForSingleObject(parent, 60000); err != nil || status != syscall.WAIT_OBJECT_0 {
		return invalid
	}
	launch := func() error {
		cmd := exec.Command(filepath.Join(root, "EroClient.exe"))
		cmd.Dir = root
		return cmd.Start()
	}
	if err = install(root, stage, launch); err != nil {
		launch()
		return err
	}
	return nil
}
func main() {
	if err := run(); err != nil {
		diagnostic(code(err))
		fmt.Println(code(err))
	}
}
