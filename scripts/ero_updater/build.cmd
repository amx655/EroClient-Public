@echo off
setlocal
cd /d "%~dp0"
set GO111MODULE=off
set CGO_ENABLED=0
set GOARCH=amd64
go test . || exit /b 1
go build -trimpath -ldflags="-s -w -H=windowsgui" -o EroUpdater.exe .
