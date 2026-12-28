@echo off
start "" /D D:\xemu D:\xemu\xemu.exe -dvd_path "%~dp0out\online11.iso" -config_path "%~dp0private\xemu\play_exact.toml" -gdb tcp:127.0.0.1:12401
