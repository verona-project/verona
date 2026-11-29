# Verona dynamic-library client

This independent Verona project links against the shared library built by
[`../dynamic-library/`](../dynamic-library/). Its executable declares the
library's C-ABI export with `external-function`, calls it with `20` and `22`,
and succeeds only when the result is `42`. Surface declarations explicitly
import Base; the manifest includes `../base/src` in its module search paths.

Build and run both projects with the self-hosted compiler from the repository
root (Darwin filenames shown):

```sh
mkdir -p build/dynamic-library
build/compiler/verona-core compile projects/dynamic-library/src/dynamic-library.vrn \
  --emit shared-library -o build/dynamic-library/libdynamic-library.dylib \
  --module-path projects/base/src
build/compiler/verona-core compile projects/dynamic-library-client/src/dynamic-library-client.vrn \
  -o build/dynamic-library/dynamic-library-client --module-path projects/base/src \
  --library-path build/dynamic-library --library dynamic-library
DYLD_LIBRARY_PATH=build/dynamic-library build/dynamic-library/dynamic-library-client
```

On Linux, use `libdynamic-library.so` and `LD_LIBRARY_PATH` instead. The library
and its generated header are written to `build/dynamic-library/`. The loader
path applies only to the final test process; no installation is required.

To build through the manifests, run the following from the repository root.
The client manifest declares the shared library as a Verona package
dependency, so set the package roots to the repository's project sources and
build output:

```sh
repo_root="$PWD"
export VERONA_SOURCE_DIR="$repo_root/projects"
export VERONA_LIBRARY_DIR="$repo_root/build"
mkdir -p "$VERONA_LIBRARY_DIR/dynamic-library"
(cd projects/dynamic-library && ../../build/verona build dynamic-library ../../build/dynamic-library)
(cd projects/dynamic-library-client && ../../build/verona build dynamic-library-client ../../build/dynamic-library-client)
```

The `dynamic-library` source package is found at
`VERONA_SOURCE_DIR/dynamic-library/src`, and its shared artifact is found at
`VERONA_LIBRARY_DIR/dynamic-library/`. These roots can point to other absolute
directories when the project sources or build outputs are elsewhere.
