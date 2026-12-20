# 在其他项目中集成

本文说明如何将 `simplehttpclient` 集成到 C++ 项目，以及如何管理 curl、libuv、OpenSSL、zlib 等依赖。

## 选择集成方式

| 方式 | 适用场景 | 特点 |
|---|---|---|
| `add_subdirectory` | 希望把本库和宿主项目一起编译、调试 | 不需要预先安装本库，但需要先准备 `deps/curl` 和 `deps/libuv` 源码 |
| `find_package` | 多个项目复用同一版本，或发布预编译 SDK | 安装包包含本库、curl、libuv 的库文件、头文件和 CMake 导出目标 |
| 手工添加头文件和链接库 | 不使用 CMake 的 Visual Studio/Xcode/Make 项目 | 可以使用，但必须自行处理全部传递依赖、链接顺序和运行时库，优先建议改用 CMake |

当前默认构建静态库。库和公开头文件要求 **C++11**，以下消费者示例也使用 C++11；CMake 最低版本为 3.18（由 bundled curl 决定）。构建本库测试时，GoogleTest v1.18 和部分测试夹具需要 C++17。

## 1. 准备构建环境

无论采用哪种方式，都需要：

- 支持 C++11 的编译器；
- CMake >= 3.18；
- OpenSSL 开发包；
- zlib 开发包；
- 对应平台的系统网络和线程库。

常见安装命令：

```bash
# Ubuntu/Debian
sudo apt-get install build-essential cmake ninja-build pkg-config \
  libssl-dev zlib1g-dev

# macOS
brew install openssl@3 pkg-config
```

macOS 找不到 OpenSSL 时，在 CMake 配置命令中加入：

```bash
-DOPENSSL_ROOT_DIR="$(brew --prefix openssl@3)"
```

Windows 推荐使用 vcpkg：

```powershell
vcpkg install openssl:x64-windows zlib:x64-windows
```

并向 CMake 传入 vcpkg 工具链：

```powershell
-DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
```

如果使用其他架构或运行时，请将 `x64-windows` 替换为所需 triplet，并保证宿主程序、本库、OpenSSL、zlib 使用一致的架构和 MSVC 运行时。

## 2. 方式一：`add_subdirectory` 源码集成

### 2.1 获取本库及 bundled 依赖

将本库加入宿主项目，例如：

```bash
mkdir -p third_party
git submodule add \
  https://github.com/hhtczengjing/simple_http_client.git \
  third_party/simple_http_client
```

然后下载 curl 和 libuv 源码：

```bash
bash third_party/simple_http_client/scripts/fetch-dependencies.sh
```

该脚本可以在任意当前目录执行，源码始终下载到本库的 `deps/` 下。

> `deps/curl` 和 `deps/libuv` 不包含在普通 Git 仓库内容中，也不再通过 `.gitmodules` 管理。因此，只执行 `git submodule update --init --recursive` 不会下载这两个依赖，必须额外执行上述脚本。

也可以直接复制完整源码目录，但必须保留 `deps/curl` 和 `deps/libuv`。

### 2.2 配置宿主项目

```cmake
cmake_minimum_required(VERSION 3.18)
project(my_app LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(third_party/simple_http_client)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE simplehttpclient)
```

作为子目录引入时：

- `SIMPLEHTTPCLIENT_BUILD_TESTS` 默认关闭，不会下载 GoogleTest；
- `SIMPLEHTTPCLIENT_INSTALL` 默认关闭，不会向宿主项目添加本库的安装规则；
- 如需在宿主安装过程中一并安装本库，显式设置 `-DSIMPLEHTTPCLIENT_INSTALL=ON`；
- 如需构建本库测试，显式设置 `-DSIMPLEHTTPCLIENT_BUILD_TESTS=ON`。

宿主项目不需要手工添加 curl/libuv 的头文件目录或链接库，`simplehttpclient` 目标会传递这些信息。

### 2.3 独立源码消费者示例

仓库中的 [`examples/consumer`](../examples/consumer) 同时支持安装包和源码树：

```bash
cmake -S examples/consumer -B build-source-consumer \
  -DSIMPLEHTTPCLIENT_CONSUMER_SOURCE_DIR=/path/to/simple_http_client
cmake --build build-source-consumer --config Release
ctest --test-dir build-source-consumer -C Release --output-on-failure
```

## 3. 方式二：安装后使用 `find_package`

### 3.1 构建并安装

在本库源码根目录执行：

```bash
cmake -S . -B build \
  -DCMAKE_BUILD_TYPE=Release \
  -DSIMPLEHTTPCLIENT_BUILD_TESTS=OFF \
  -DSIMPLEHTTPCLIENT_INSTALL=ON \
  -DCMAKE_INSTALL_PREFIX=/path/to/simplehttpclient-sdk

cmake --build build --config Release --parallel
cmake --install build --config Release
```

多配置生成器（Visual Studio、Xcode）请保留 `--config Release`。安装目录大致如下：

```text
simplehttpclient-sdk/
├── include/
│   ├── simple_http_client/
│   ├── net/
│   ├── base/
│   ├── curl/
│   ├── uv.h
│   └── ...
├── lib/
│   ├── libsimplehttpclient.a / simplehttpclient.lib
│   ├── libcurl.a / libcurl.lib
│   ├── libuv.a / uv_a.lib
│   └── cmake/simplehttpclient/
│       ├── simplehttpclientConfig.cmake
│       ├── simplehttpclientConfigVersion.cmake
│       └── simplehttpclientTargets.cmake
└── share/doc/simplehttpclient/
```

如果构建动态库，Windows 的 DLL 通常位于 `bin/`。

当前没有为 Debug/Release 库设置不同的文件名后缀。将多种配置安装到同一个前缀会覆盖同名库，建议每种配置使用独立安装前缀，或只向发布前缀安装 Release。

### 3.2 在宿主项目中查找包

```cmake
cmake_minimum_required(VERSION 3.18)
project(my_app LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(simplehttpclient 1.0 CONFIG REQUIRED)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE simplehttpclient::simplehttpclient)
```

配置时将 `CMAKE_PREFIX_PATH` 指向安装前缀，而不是 `lib/cmake/simplehttpclient`：

```bash
cmake -S . -B build \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH=/path/to/simplehttpclient-sdk
cmake --build build --config Release
```

Windows 使用 vcpkg 提供 OpenSSL/zlib 时，还要保留同一个 vcpkg 工具链：

```powershell
cmake -S . -B build `
  -DCMAKE_PREFIX_PATH="C:/path/to/simplehttpclient-sdk" `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
```

包配置会通过 `find_dependency` 查找 OpenSSL、ZLIB 和 Threads。随包安装的 curl/libuv 不需要宿主再次 `find_package(CURL)` 或 `find_package(libuv)`。

为兼容已有代码，包中还提供以下便利别名（仅在目标尚不存在时创建）：

- `CURL::libcurl`
- `PkgConfig::LIBUV`

新代码应优先链接 `simplehttpclient::simplehttpclient`，不要依赖这些别名。

### 3.3 验证安装包

可以使用仓库自带的独立消费者：

```bash
cmake -S examples/consumer -B build-consumer \
  -DCMAKE_PREFIX_PATH=/path/to/simplehttpclient-sdk
cmake --build build-consumer --config Release
ctest --test-dir build-consumer -C Release --output-on-failure
```

不带参数运行消费者只会读取默认超时并验证链接，不会访问网络；传入 URL 会执行真实 GET 请求。

## 4. 代码中的包含方式

普通业务代码只需要公开易用 API：

```cpp
#include <simple_http_client/simple_http_client.h>
```

日志接口：

```cpp
#include <simple_http_client/logger.h>
```

高级/兼容接口可能引用 `net/`、`base/`、`curl/` 和 `uv.h`，因此安装包保留了完整公开 include 树。手工拷贝头文件时，不能只复制 `simple_http_client/simple_http_client.h` 和 `http_response.h` 后就假定所有高级头文件可用。

## 5. 依赖版本与功能管理

### 5.1 当前依赖策略

| 依赖 | 来源 | 管理方式 |
|---|---|---|
| curl | `deps/curl`，默认 `curl-8_21_0` | 由 `scripts/fetch-dependencies.sh` 下载，随本库一起构建并可随包安装 |
| libuv | `deps/libuv`，默认 `v1.52.1` | 同上 |
| OpenSSL | 操作系统、Homebrew 或 vcpkg | 不在本仓库中固定版本；当前 HTTPS 配置强制需要 |
| zlib | 操作系统、Xcode SDK 或 vcpkg | 当前 `CURL_ZLIB=ON`，构建和消费时都需要 |
| Threads/pthread | 系统 | 由 CMake 查找 |
| GoogleTest/GoogleMock | 已安装包或固定版本的 FetchContent | 仅本库测试需要 |

可以通过环境变量覆盖脚本引用：

```bash
CURL_REF=curl-8_21_0 \
LIBUV_REF=v1.52.1 \
bash scripts/fetch-dependencies.sh
```

脚本不会自动更新已经存在的依赖目录，也不会覆盖其中的本地修改。升级 curl/libuv 时，应在独立工作区切换到目标版本、重新运行完整测试，并记录实际验证过的提交。对于需要严格可复现的发布，建议在 CI 或内部源码镜像中固定经过验证的提交和源码校验值。

### 5.2 默认关闭的 curl 功能

为减少第三方依赖，当前默认关闭：

- HTTP/2（nghttp2）和 HTTP/3（ngtcp2/quiche）；
- brotli、zstd；
- libidn2 国际化域名；
- libpsl、libssh2、GSASL；
- LDAP。

因此默认安装包不需要这些库。若自行启用这些可选功能，需要同时在宿主环境和包配置中补充对应的 `find_dependency`，并重新验证导出的链接接口。

### 5.3 避免混合多套 curl

当前版本默认编译并链接 bundled curl。如果宿主程序还链接另一套系统 curl，可能出现重复符号、不同 OpenSSL 状态或运行时冲突。建议：

- 一个最终可执行目标只使用一套 curl；
- 统一 curl、OpenSSL 的来源和动态/静态链接方式；
- 需要复用系统 curl/libuv 时，先评估并补充本库的系统依赖选项，而不是在同一目标中混合两套实现。

### 5.4 C++ 标准与 ABI

- `simplehttpclient` 的公开编译特性为 `cxx_std_11`，使用安装包或源码目标时不会强制宿主项目升级到 C++17。
- 测试目录会单独使用 C++17；如果只构建和安装库，不需要 C++17 测试环境。
- 降低语言标准不等于消除 ABI 差异。预编译库仍需与宿主项目匹配编译器系列、架构、MSVC 运行时以及 libstdc++ 的 `_GLIBCXX_USE_CXX11_ABI` 配置。

## 6. 动态库与运行时分发

默认推荐使用静态 `simplehttpclient`、curl 和 libuv，以减少运行时库数量。若使用动态库：

- Windows 需要将本库及依赖的 DLL、OpenSSL DLL 放到可执行文件目录或 `PATH` 中，并保持 MSVC 运行时一致；
- Linux 需检查 `ldd` 和 RPATH；
- macOS 需检查 `otool -L`，必要时使用 `install_name_tool` 调整 `@rpath`；
- 不要只复制可执行文件而遗漏 OpenSSL 等动态依赖。

随包附带的 curl、libuv 和本库许可证位于 `share/doc/simplehttpclient/`。二进制分发时应保留这些许可证文件。

## 7. 常见问题

### `find_package` 找不到 `simplehttpclient`

检查：

1. 是否已经执行 `cmake --install`；
2. `CMAKE_PREFIX_PATH` 是否指向安装前缀；
3. 安装前缀下是否存在 `lib/cmake/simplehttpclient/simplehttpclientConfig.cmake`；
4. 编译器架构是否与安装包一致。

### 找不到 OpenSSL

Linux 安装 `libssl-dev`，macOS 安装 `openssl@3` 并设置 `OPENSSL_ROOT_DIR`，Windows 使用匹配架构的 vcpkg triplet 和工具链。

### 找不到 ZLIB

安装 zlib 开发包，或在 Windows 上通过 vcpkg 安装 zlib。不要只复制 `zlib.dll` 而没有对应的开发头文件和 `.lib`。

### 链接时出现重复符号或找不到系统库

优先链接 CMake 目标 `simplehttpclient::simplehttpclient`，不要手工只添加 `simplehttpclient` 静态库。CMake 导出目标会带上 curl、libuv、Threads、OpenSSL、zlib 和平台系统库的依赖关系。

### 直接 FetchContent 本仓库后缺少 `deps/curl` 或 `deps/libuv`

当前 CMake 尚不会自动下载这两个依赖。请先执行 `scripts/fetch-dependencies.sh`，或使用包含完整 `deps/` 的源码包。
