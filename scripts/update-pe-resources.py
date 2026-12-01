"""Rewrite the resource section of a PE image with the Windows resource update API.

Tools that add or replace resources after linking (localization and Game
Explorer packaging, for example) use BeginUpdateResource/UpdateResource/
EndUpdateResource. The API rebuilds the whole .rsrc section with its own
layout; for example every resource directory gets version 4.0, while the
linker's cvtres writes 0.0. This script reproduces that step: it reads all
resources of the image, deletes them and adds them again in directory order.
The resource data itself is unchanged.

Usage: update-pe-resources.py <image>
"""
import ctypes
import importlib.util
import os
import sys
from ctypes import wintypes

kernel32 = ctypes.WinDLL('kernel32', use_last_error=True)
kernel32.BeginUpdateResourceW.restype = wintypes.HANDLE
kernel32.BeginUpdateResourceW.argtypes = [wintypes.LPCWSTR, wintypes.BOOL]
kernel32.UpdateResourceW.restype = wintypes.BOOL
kernel32.UpdateResourceW.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p,
                                     wintypes.WORD, ctypes.c_void_p, wintypes.DWORD]
kernel32.EndUpdateResourceW.restype = wintypes.BOOL
kernel32.EndUpdateResourceW.argtypes = [wintypes.HANDLE, wintypes.BOOL]


def load_reader():
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'extract-pe-resources.py')
    spec = importlib.util.spec_from_file_location('extract_pe_resources', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main():
    image = sys.argv[1]
    reader = load_reader()
    items = list(reader.resources(reader.Image(image)))
    keep = []

    def identifier(value):
        if isinstance(value, int):
            return ctypes.c_void_p(value)
        text = ctypes.create_unicode_buffer(value)
        keep.append(text)
        return ctypes.cast(text, ctypes.c_void_p)

    handle = kernel32.BeginUpdateResourceW(image, True)
    if not handle:
        raise ctypes.WinError(ctypes.get_last_error())
    for kind, name, language, data in items:
        buffer = ctypes.create_string_buffer(data, len(data))
        keep.append(buffer)
        if not kernel32.UpdateResourceW(handle, identifier(kind), identifier(name), language,
                                        buffer, len(data)):
            error = ctypes.get_last_error()
            kernel32.EndUpdateResourceW(handle, True)
            raise ctypes.WinError(error)
    if not kernel32.EndUpdateResourceW(handle, False):
        raise ctypes.WinError(ctypes.get_last_error())


if __name__ == '__main__':
    main()
