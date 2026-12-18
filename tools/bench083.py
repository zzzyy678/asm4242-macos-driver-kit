"""Sequential exFAT workload extracted from the port 1 run, without site access.

Requires a verified volume and a live health check.
Importing this module or running it as a script never starts a benchmark.
"""
import fcntl
import mmap
import os
import plistlib
import struct
import subprocess
from time import perf_counter


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def measure(mount, device, check):
    """Write and read a 6 GiB temporary file. check() must confirm the
    intended live NVMe, volume, USB4 link and cooling, or raise an error.
    Never pass a device node as mount. Returns timings including write sync.
    """
    require(callable(check), 'Missing health check')
    check()
    v = plistlib.loads(subprocess.check_output(
        ['/usr/sbin/diskutil', 'info', '-plist', mount], timeout=10))
    require(os.path.ismount(mount) and os.path.realpath(mount) == mount and
            os.path.dirname(mount) == '/Volumes' and v['MountPoint'] == mount and
            v['DeviceIdentifier'] == device and v['BusProtocol'] == 'PCI-Express' and
            v['FilesystemType'] == 'exfat' and not v['Internal'] and
            v['WritableVolume'] and v['FreeSpace'] > 10*2**30, 'Unexpected volume')
    block, count = 2**22, 512
    results = []
    name = '.asm4242-speed-' + os.urandom(12).hex() + '.tmp'
    d = os.open(mount, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
    try:
        require(os.fstat(d).st_dev == os.stat(mount).st_dev, 'Mount changed')
        check()
        fd = os.open(name, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW, 0o600, dir_fd=d)
        try:
            with mmap.mmap(-1, block) as buf:
                buf[:] = os.urandom(block)
                tail = buf[-64:]
                # exFAT assigns a new inode on first allocation.
                require(os.write(fd, buf) == block, 'Short warmup')
                fcntl.fcntl(fd, fcntl.F_FULLFSYNC)
                ident = os.fstat(fd)
                require(os.path.samestat(ident, os.stat(name, dir_fd=d, follow_symlinks=False)), 'File changed')
                os.lseek(fd, 0, os.SEEK_SET)
                for mode in ('Write', 'Read'):
                    writing = mode == 'Write'
                    if not writing:
                        new = os.open(name, os.O_RDONLY | os.O_NOFOLLOW, dir_fd=d)
                        old, fd = fd, new
                        os.close(old)
                        require(os.path.samestat(os.fstat(fd), ident), 'File changed on reopen')
                    fcntl.fcntl(fd, fcntl.F_NOCACHE, 1)
                    for part in range(3):
                        check()
                        start = perf_counter()
                        for j in range(count):
                            i = part*count + j
                            if writing:
                                struct.pack_into('<Q', buf, 0, i)
                                require(os.write(fd, buf) == block, 'Short write')
                            else:
                                require(os.readv(fd, [buf]) == block, 'Short read')
                                require(struct.unpack_from('<Q', buf, 0)[0] == i and
                                        buf[-64:] == tail, 'Block marker mismatch')
                        if writing:
                            fcntl.fcntl(fd, fcntl.F_FULLFSYNC)
                        dt = perf_counter() - start
                        results.append(dict(mode=mode, part=part+1, seconds=dt,
                                            MBps=round(block*count/dt/1e6, 2),
                                            flush='F_FULLFSYNC' if writing else None))
                check()
        finally:
            try:
                # Compare the live descriptor with this directory entry even
                # if exFAT has assigned an inode since the file was created.
                require(os.path.samestat(os.fstat(fd), os.stat(name, dir_fd=d, follow_symlinks=False)),
                        'File changed, refusing cleanup')
                os.unlink(name, dir_fd=d)
            finally:
                os.close(fd)
    finally:
        os.close(d)
    return results
