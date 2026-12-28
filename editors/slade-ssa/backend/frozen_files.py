"""Read-only metadata view of already bounded, immutable source bytes.

Only metadata readers use this path interface. Compiler adapters receive a real
private directory, materialized lazily on a cache miss. No process-wide monkey
patches, filesystem fallbacks or mtime-based reuse.
"""
from pathlib import PurePosixPath
from types import MappingProxyType, SimpleNamespace


class FrozenPath:
    def __init__(self, files, path='.'):
        self.files = files if isinstance(files, MappingProxyType) else MappingProxyType(dict(files))
        self.path = PurePosixPath(path)

    def joinpath(self, *parts):
        return FrozenPath(self.files, self.path.joinpath(*parts))

    def __truediv__(self, part):
        return self.joinpath(part)

    @property
    def parent(self):
        return FrozenPath(self.files, self.path.parent)

    def resolve(self):
        return self

    def relative_to(self, other):
        return self.path.relative_to(other.path)

    def is_relative_to(self, other):
        return self.path.is_relative_to(other.path)

    def is_file(self):
        return self.path.as_posix() in self.files

    def is_dir(self):
        prefix=self.path.as_posix()
        return prefix=='.' or any(name.startswith(prefix+'/') for name in self.files)

    def exists(self):
        return self.is_file() or self.is_dir()

    def stat(self):
        return SimpleNamespace(st_size=len(self.read_bytes()))

    def read_bytes(self):
        try:return self.files[self.path.as_posix()]
        except KeyError:raise FileNotFoundError(str(self.path)) from None

    def read_text(self, encoding='utf-8'):
        return self.read_bytes().decode(encoding)
