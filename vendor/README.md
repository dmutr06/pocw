# Vendored dependencies

Third-party sources, unmodified. Each directory keeps its upstream license.

| Directory | Project | Version | Origin | What is vendored |
| --- | --- | --- | --- | --- |
| `crow/` | Crow (BSD-3-Clause) | v1.3.5 | https://github.com/CrowCpp/Crow/releases/tag/v1.3.5 | release asset `crow_all.h` |
| `asio/` | Asio, standalone (BSL-1.0) | asio-1-39-0 | https://github.com/chriskohlhoff/asio/tree/asio-1-39-0 | `asio/include` headers |
| `httplib/` | cpp-httplib (MIT) | v0.65.0 | https://github.com/yhirose/cpp-httplib/tree/v0.65.0 | `httplib.h` |
| `doctest/` | doctest (MIT) | v2.5.3 | https://github.com/doctest/doctest/tree/v2.5.3 | `doctest/doctest.h` |

Checksums (SHA-256):

```text
079b1b59cb7c906f5a1a386bf008cde4f5f21b34dc3d783a022bebd8b330f15e  vendor/crow/crow_all.h
17d85dcf129d3cc67eefba846608016f43882c9de7fae811a930f9736a10eeaa  vendor/httplib/httplib.h
cfd518a3ef90f67e1f3ba514df23fb3627437de1a2feeba78cf5062a40021421  vendor/doctest/doctest.h
```

`crow_all.h` matches the checksum published with the Crow release.

Build flags: `-DASIO_STANDALONE` and `-Ivendor/asio/include`. Crow compression and SSL stay off, so there is no zlib or OpenSSL dependency.

Updating: replace the files from the new release, update this table and the checksums, and rebuild.
