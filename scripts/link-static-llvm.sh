#!/bin/sh
# Adapt the bootstrap compiler's -lLLVM argument to a static LLVM link.
set -eu
set -f

link_llvm=no
link_lld=no
for argument do
    shift
    case "$argument" in
        -lLLVM) link_llvm=yes ;;
        -lverona-lld|-l:libverona-lld.a) link_lld=yes; set -- "$@" "$argument" ;;
        *) set -- "$@" "$argument" ;;
    esac
done

if [ "$link_llvm" = no ] && [ "$link_lld" = no ]; then
    exec "$VERONA_LLVM_CLANG" "$@"
fi

libdir=$("$LLVM_CONFIG" --libdir)
libraries=$("$LLVM_CONFIG" --link-static --libnames)
system_libraries=$("$LLVM_CONFIG" --link-static --system-libs)

if [ -z "$libraries" ]; then
    echo "static LLVM linking failed: llvm-config returned no component archives" >&2
    exit 1
fi

if [ "$link_lld" = yes ]; then
    for library in lldELF lldMachO lldCommon; do
        archive="$LLD_LIBDIR/lib$library.a"
        if [ ! -f "$archive" ] || [ ! -r "$archive" ]; then
            echo "static LLD linking failed: cannot read $archive" >&2
            exit 1
        fi
        set -- "$@" "$archive"
    done
fi

# LLVM references can also come from Verona archives. Append the LLVM
# archives after all the seed's inputs, in llvm-config's order.
for library in $libraries; do
    archive="$libdir/$library"
    if [ ! -f "$archive" ] || [ ! -r "$archive" ]; then
        echo "static LLVM linking failed: cannot read $archive" >&2
        exit 1
    fi
    set -- "$@" "$archive"
done

case "$(uname -s):${DEVELOPER_DIR:-}" in
    Darwin:/nix/store/*)
        # The Nix SDK can omit stubs for macOS system libraries such as libxml2.
        sdk=$(unset DEVELOPER_DIR SDKROOT; /usr/bin/xcrun --sdk macosx --show-sdk-path)
        set -- "$@" -L "$sdk/usr/lib" -Wl,-dead_strip_dylibs
        ;;
esac

# llvm-config prints the system libraries as whitespace-separated linker flags.
# Globbing is disabled so those flags pass through literally.
exec "$VERONA_LLVM_CLANG" --driver-mode=g++ "$@" $system_libraries
