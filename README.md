# QDOS GCC extra tools

Run `autoconf` from the source directory to regenerate `configure`.

To build the original 32-bit Windows executables with MinGW-w64:

```sh
./configure --host=i686-w64-mingw32
make
```

This builds `qdos-as.exe` and `qdos-ar.exe` with static linking and stripped
symbols by default. Supply `LDFLAGS` to override those defaults.

For a native build, run `./configure` followed by `make`. You can also
configure from a separate build directory by invoking the source tree's
`configure` script from that directory.

On Windows, the wrappers look for `as68.exe`, `slb.exe`, and `qdos-cpp.exe`
beside the wrapper executables. Native Unix builds run `as68` and `slb`
from `PREFIX/bin`, which defaults to `/usr/local/bin`. Use
`./configure --prefix=/path/to/toolchain` to change the compiled-in tool path.
The `--bindir` option controls where `make install` places the wrappers.

Run `make install` to build and install both wrappers into the configured
`bindir`. To stage the install under a separate root, run
`make install DESTDIR=/path/to/staging`.

The `qdos-as` wrapper forwards assembler options to `as68`. For a source
whose first line contains `#`, it skips that line and runs `qdos-cpp` with
the supplied `-D` definitions and the source directory on the include path.
On Unix it searches `PATH` for `qdos-cpp`. It restores the original source after assembly and saves
available preprocessed output as `source.i` on failure.

Run `make mrproper` to remove the built wrappers and the files generated
by `./configure`, including its default cache. Run `./configure` again
before rebuilding.
