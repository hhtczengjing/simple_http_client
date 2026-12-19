# 覆盖率

覆盖率统计包含实际参与构建的 `src/` 实现，以及 `include/simple_http_client/`、`include_internal/`、`include/internal/` 中的活动内联代码。测试代码、第三方依赖、构建目录和未参与编译的 legacy 实现不计入分母。

CI 合并所有非外部测试产生的 `.gcda` 数据，包括 `unit`、`integration` 和 `smoke`，不是只统计 GoogleTest 单元测试。门槛只针对**行覆盖率**，分支覆盖率仅作参考。

## 本地生成

安装 gcovr（CI 使用 8.9）和 GCC/Clang 工具链，然后执行：

```bash
cmake -S . -B build-coverage -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DSIMPLEHTTPCLIENT_BUILD_TESTS=ON \
  -DSIMPLEHTTPCLIENT_INSTALL=OFF \
  -DSIMPLEHTTPCLIENT_ENABLE_COVERAGE=ON
cmake --build build-coverage --parallel

# 避免已删除或替换的旧测试留下过期计数。
find build-coverage -name '*.gcda' -delete
ctest --test-dir build-coverage --output-on-failure \
  -LE '^external$' --no-tests=error

COVERAGE_MIN_LINES=0 scripts/coverage.sh build-coverage coverage-report
```

报告输出：

- `coverage.txt`：逐文件行覆盖率和未覆盖行号
- `coverage.xml`：Cobertura XML
- `summary.json`：汇总数据
- `index.html`：带源码标注的 HTML 报告

macOS 可使用 Xcode 自带的 gcov：

```bash
GCOV="xcrun llvm-cov gcov" GCOVR=gcovr \
  COVERAGE_MIN_LINES=0 scripts/coverage.sh
```

最终 CI 门槛为 `COVERAGE_MIN_LINES=90`。新增排除标记必须说明原因，且只能用于无法通过公开输入触发的防御代码、平台/故障注入专属路径，不应整文件排除公共 API 或正常业务逻辑。

当前排除项仅覆盖以下类别：

- `uv_loop_init`、`uv_async_init`、`uv_timer_init` 和 curl multi/socket action 等需要故障注入的初始化或系统调用失败分支。
- 外部 watcher 泄漏导致的 persistent `UV_EBUSY` 清理失败。
- `2^64` timer ID 回绕和实际时钟持续时间不可能达到的溢出分支。
- 传输栈启动失败、异步启动时的 `bad_alloc`/未知异常处理。

正常 HTTP 状态码、重定向、超时、TLS、文件读写、表单、取消和 manager 关闭路径均不得通过排除标记隐藏。
