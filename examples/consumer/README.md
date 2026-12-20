# External consumer example

This directory is a standalone C++ project that consumes
`simplehttpclient`. See [the integration guide](../../docs/INTEGRATION.md)
for platform-specific OpenSSL, zlib and vcpkg setup.

## Use an installed package

```bash
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH="/path/to/simplehttpclient-sdk"
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Use the source tree with add_subdirectory

Fetch the bundled dependencies first, then configure:

```bash
cmake -S . -B build-source \
  -DSIMPLEHTTPCLIENT_CONSUMER_SOURCE_DIR="/path/to/simple_http_client"
cmake --build build-source --config Release
ctest --test-dir build-source -C Release --output-on-failure
```

Run the executable with a URL to perform a real request:

```bash
./build/simple_http_client_consumer https://example.com
```
