# Lesson 5.4｜RK3576 真实 SPI 采样的周期与抖动

## 与上传工程的差异

- 修复 AS5047P 初始化返回类型 `uint8_t` → `int`；初始化失败立即退出。
- 补齐 `<string.h>`，删除当前目标中历史线程课程的无关源文件。
- 线程退出后关闭 SPI fd；增加失败路径清理。
- 在生产者统一处理周期休眠，不再因 SPI 失败跳过等待。
- 统计 `attempted/spi_errors/encoder_errors/generated/dropped`，避免把硬件读取失败误认为队列丢样。
- 支持 `relative`（原始相对睡眠）和 `absolute`（单调时钟绝对截止时刻）两种调度方式。
- 测量相邻采样尝试开始时刻的 `avg/min/max`；额外统计 SPI 平均/最大耗时及错过的截止时刻。
- 仍然**没有进行真正的网络上传**：`processed` 只是消费者完成模拟处理数量。
- 相对/绝对测试只对**实际板端**有意义；HOST 无 `/dev/spidev0.0` 时只能检查编译与初始化错误处理。

## 交叉编译

```bash
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$PWD/toolchain-aarch64.cmake" -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 4
file build/enc_ver_circlebuf_thread_rk
scp build/enc_ver_circlebuf_thread_rk root@192.168.100.2:/root/
```

## 四组实验

```bash
/root/enc_ver_circlebuf_thread_rk normal relative
/root/enc_ver_circlebuf_thread_rk normal absolute
/root/enc_ver_circlebuf_thread_rk slow relative
/root/enc_ver_circlebuf_thread_rk slow absolute
```

依次记录 `avg/min/max interval`、`spi avg/max`、`missed_deadlines`、`generated/dropped/consumed`。

### 注意

- `clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, ...)` 使用固定的计划时刻，减少**累计漂移**，但不保证 Linux 硬实时，也不保证每次调度都准点。
- 采样期望周期 ≠ 两次 SPI 读开始/结束的精确周期：当前统计的是相邻**采样尝试开始时刻**，而 `sample_t.time_ns` 记录在 SPI 读完成时。
- 一旦某轮任务耗时超过预定周期，本实验会跳过已错过的调度时刻，避免快速连发追赶。`missed_deadlines` 表示跳过的目标周期数，**不是丢弃队列样本数**。
- 如需真正研究“信号中断后优雅退出”，后续应将信号管理移入 gateway/main 模块，使用 `sigwait()` 或自管信号处理逻辑；当前暂时沿用你原本的 `g_running`。
- 在程序运行期间打断点会严重改变调度时序；测量性能时不要停在 GDB 断点上。
