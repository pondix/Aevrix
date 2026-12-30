"""Test-only DLL lifetime helper. Call close only after all native invocations finish."""
import ctypes
import os
import _ctypes
from contextlib import contextmanager

class NativeLibraries:
    def __init__(self): self.libs=[]
    def load(self,path):
        lib=ctypes.CDLL(str(path))
        self.libs.append(lib)
        return lib
    def close(self):
        while self.libs:
            lib=self.libs.pop()
            if os.name=='nt': _ctypes.FreeLibrary(lib._handle)
            else: _ctypes.dlclose(lib._handle)
    def __enter__(self): return self
    def __exit__(self,*exc): self.close()
