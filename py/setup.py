from setuptools import setup, Extension
import pybind11
import sys

extra_args = ['-std=c++17', '-O3']
if sys.platform == 'win32':
    extra_args = ['/std:c++17', '/O2']

ext_modules = [
    Extension(
        "gd_core",
        ["bindings.cpp"],
        include_dirs=[pybind11.get_include()],
        language='c++',
        extra_compile_args=extra_args,
    ),
]

setup(
    name="gd_core",
    ext_modules=ext_modules
)