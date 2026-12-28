"""Bound ZIP metadata before zipfile allocates its complete central directory."""
from contextlib import contextmanager
import io
from pathlib import Path
import struct
import zipfile
import zlib
from png_profile import require


def preflight(stream, max_entries, max_bytes):
    stream.seek(0, 2)
    size = stream.tell()
    require(22 <= size <= max_bytes, 'ZIP container exceeds limits')
    tail_size = min(size, 65557)
    stream.seek(size - tail_size)
    tail = stream.read(tail_size)
    end = tail.rfind(b'PK\x05\x06')
    require(end >= 0 and end + 22 <= len(tail), 'missing ZIP end record')
    disk, start_disk, count_disk, count, directory_size, offset, comment = struct.unpack_from('<4H2IH', tail, end + 4)
    require(end + 22 + comment == len(tail), 'invalid ZIP end/comment length')
    require(disk == start_disk == 0 and count_disk == count, 'multi-disk ZIP unsupported')
    require(count <= max_entries and count != 65535 and offset != 0xffffffff and directory_size != 0xffffffff,
            'ZIP entry limit or unsupported ZIP64')
    require(directory_size <= min(8 * 1024 * 1024, max_entries * 1024 + 65536), 'ZIP metadata exceeds limits')
    require(offset + directory_size == size - tail_size + end, 'invalid ZIP directory bounds')
    at, actual = offset, 0
    while at < offset + directory_size:
        require(actual < max_entries and at + 46 <= offset + directory_size, 'ZIP entry limit or truncated directory')
        stream.seek(at)
        header = stream.read(46)
        require(len(header) == 46 and header[:4] == b'PK\x01\x02', 'invalid ZIP directory record')
        version, flags, method = struct.unpack_from('<3H', header, 6)
        # STORE/DEFLATE, optional data descriptor, UTF-8 and deflate level bits.
        # Reject unsupported features before ZipFile can throw NotImplementedError.
        require(version <= 20 and method in (0, 8) and not flags & ~0x080e and
                (method == 8 or not flags & 6), 'unsupported ZIP version, flags or compression')
        name, extra, note = struct.unpack_from('<3H', header, 28)
        local_offset = struct.unpack_from('<I', header, 42)[0]
        require(local_offset + 30 <= offset, 'invalid ZIP local header bounds')
        central_name = stream.read(name)
        stream.seek(local_offset)
        local = stream.read(30)
        require(len(local) == 30 and local[:4] == b'PK\x03\x04' and
                struct.unpack_from('<3H', local, 4) == (version, flags, method),
                'ZIP local/central header mismatch')
        local_name, local_extra = struct.unpack_from('<2H', local, 26)
        compressed = struct.unpack_from('<I', header, 20)[0]
        require(local_name == name and stream.read(local_name) == central_name and
                local_offset + 30 + local_name + local_extra + compressed <= offset,
                'invalid ZIP local name or payload bounds')
        if not flags & 8:
            require(local[14:26] == header[16:28], 'ZIP local/central sizes or CRC mismatch')
        at += 46 + name + extra + note
        require(at <= offset + directory_size, 'truncated ZIP directory fields')
        actual += 1
    require(actual == count, 'ZIP entry count mismatch')
    stream.seek(0)


@contextmanager
def open_zip(source, max_entries, max_bytes):
    """Preflight and decode the same open bytes; normalize malformed input only."""
    stream = io.BytesIO(source) if isinstance(source, bytes) else Path(source).open('rb')
    try:
        preflight(stream, max_entries, max_bytes)
        with zipfile.ZipFile(stream) as archive:
            yield archive
    except (zipfile.BadZipFile, zlib.error, EOFError, NotImplementedError) as error:
        raise ValueError('invalid ZIP: ' + str(error)) from error
    finally:
        stream.close()
