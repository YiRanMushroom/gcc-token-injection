# The native build cache

`-fnative-source=<file>` (repeatable) names C++ sources that the compiler
builds into the native library of the translation unit. The build happens at
the first `std::meta::native_call`. The library is then loaded like one given
with `-fnative-macro-lib=`. The compiler compiles and links with its own
driver (`COLLECT_GCC`), never with a g++ found on PATH. The native compile
gets these options:

- the `-B`, `-I`, `-isystem`, `-iquote`, `-L` and `-nostdinc(++)` options
  of the compiler's own command line;
- `-std=c++26 -freflection -ftoken-injection -fmetaclass -ftoken-reflections
  -fPIC -DTOKEN_INJECTION_RUNTIME`;
- `-fnative-source-options=` (repeatable, joined with spaces);
- the diagnostic format options of the compiler's command line
  (`-fdiagnostics-*`, `-fmessage-length=`). These are not part of any key.

The link gets `-shared -fPIC` plus the same options.

## Options

| option | meaning |
|---|---|
| `-fnative-cache=<dir>` | the cache directory; default `$XDG_CACHE_HOME/gtl-native`, else `~/.cache/gtl-native`, else `%LOCALAPPDATA%\gtl-native` |
| `-fnative-jobs=<n>` | compile at most n sources at once (default: number of processors) |
| `-fnative-source-verbose` | report, as notes, whether each object and the library were found in the cache, compiled (with the command), linked or built by another compiler |

## Layout

```
<cache>/manifest/<source key>   one line per object built from that source:
                                object key, then each included header and
                                its content hash
<cache>/obj/<object key>.o      objects
<cache>/lib/<library key>.so    libraries
<cache>/lock/<key>.lock         a build in progress
<cache>/tmp/                    files being written
```

## Keys

All keys are MD5 hashes of content only. They never involve the translation
unit or the path of a source, so one cache serves every translation unit and
project.

- **compiler identity**: version string, plus path, size and time of the
  driver and of the compiler binary. A rebuilt compiler therefore never
  reuses old objects.
- **source key**: hash of the compiler identity, the compile options and the
  source content.
- **object key**: hash of the source key and every included header with its
  content. The headers come from the `-MD` depfile of the compile.
- **library key**: hash of the compiler identity, the sorted object keys and
  the link options.

## Lookup and build

1. Hash the source to get its source key.
2. Read the manifest lines of that key. A line is a hit when every header it
   lists still has the recorded content. This takes one hashing pass and no
   compile.
3. Compile the missing objects in parallel (`-fnative-jobs=`). Each compile
   writes to `tmp/` and is renamed into `obj/` atomically, and its manifest
   line is appended with a single `O_APPEND` write.
4. Find or link the library the same way.

A build holds `lock/<key>.lock`, created with `O_EXCL`. Another compiler that
needs the same key waits for the lock to go away and then takes the result.
A lock older than ten minutes is treated as left behind by a compiler that
died, and is taken over.

## Errors

A native compile or link error is an error of the requesting translation
unit, at the first `native_call`. The native compiler's output is included
as a note.

## Other users of the cache

The entry points in `gcc/cp/native-build.h` are object-granular:
`native_build_objects` finds or builds objects, and `native_build_library`
finds or links a library from object keys. Later users, such as one object
per template instantiation, can add objects to the same cache.

## Clearing

The cache can be deleted at any time, except while a compiler is using it.
