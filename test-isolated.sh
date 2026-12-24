#!/bin/sh
# Запуск в отдельном сетевом пространстве, не меняет основную сеть.
set -eu
unshare -Urn python3 - <<'PYTHON'
#!/usr/bin/env python3
# Run only under unshare -Urn: configure loopback in the new namespace.
import fcntl
import socket
import struct
import subprocess

with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
    req = struct.pack('16sH2s4s8s', b'lo', socket.AF_INET, b'\0\0',
                      socket.inet_aton('192.168.1.100'), b'\0' * 8)
    fcntl.ioctl(sock, 0x8916, req)  # SIOCSIFADDR
    req = struct.pack('16sH14s', b'lo', 1, b'\0' * 14)
    fcntl.ioctl(sock, 0x8914, req)  # SIOCSIFFLAGS, IFF_UP
print('Isolated Linux namespace: 192.168.1.100 assigned to lo', flush=True)
subprocess.run(['./lab1'], check=True)
PYTHON
