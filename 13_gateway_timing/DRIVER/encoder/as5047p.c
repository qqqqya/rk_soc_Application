#include "as5047p.h"
#include "spi.h"

#include <stdio.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <signal.h>
#include <string.h>
/* 仅供AS5047P协议模块内部使用 */
#define AS5047P_READ_BIT      0x4000U
#define AS5047P_ERROR_BIT     0x4000U
#define AS5047P_PARITY_BIT    0x8000U
#define AS5047P_DATA_MASK     0x3FFFU

/* ========================================
 * 2. 数据统计结构体
 * ======================================== */

typedef struct {
    unsigned int total;         // 总采样请求次数
    unsigned int success;       // 有效采样次数
    unsigned int spi_error;     // SPI传输错误次数
    unsigned int parity_error;  // 偶校验错误次数
    unsigned int ef_error;      // 编码器EF错误次数
} sample_stats_t;
// 程序运行标志
volatile sig_atomic_t g_running = 1;
static void signal_handler(int sig){
    (void)sig;

    // 信号处理函数只修改运行标志
    g_running = 0;
}
int as5047p_init(void){
    const char *device = SPI_DEVICE;// "/dev/spidev0.0"

    // 注册退出信号
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    /* ---------- 第一步：打开SPI设备 ---------- */

    int fd = open(device, O_RDWR);
    if (fd < 0){
        perror("open SPI");
        return -1;
    }

    /* ---------- 第二步：配置SPI ---------- */

    if (spi_config(fd) < 0){
        close(fd);
        return -1;
    }
    // 等待传感器初始化完成
    delay_us(100000);

    /* ---------- 第三步：检查磁场状态 ---------- */

    if (encoder_check_diag(fd) < 0){////这里取消磁场过弱的检查
        close(fd);
        return -1;
    }

    printf("===== AS5047P MODULE DEMO =====\n");
    printf("Device: %s\n", device);
    // printf("Sample delay: %u us\n", SAMPLE_US);
    printf("Press Ctrl+C to exit.\n\n");

    /* ---------- 第四步：循环采样 ---------- */
    return fd;
}
 /* ========================================
 * 4. AS5047P 协议处理
 * ======================================== */

/**
 * @brief 计算16位数据中1的数量是否为奇数。
 * @param value 待检查的数据。
 * @return 奇数个1返回1，偶数个1返回0。
 */
static uint8_t as5047p_parity(uint16_t value){
    uint8_t parity = 0;

    for (int i = 0; i < 16; i++){
        parity ^= (uint8_t)(value & 0x01U);     // 逐位异或，统计1的数量
        value >>= 1;
    }

    return parity;
}


/**
 * @brief 生成AS5047P寄存器读取命令。
 * @param reg 低14位寄存器地址。
 * @return 带有偶校验位的16位读取命令。
 */
static uint16_t as5047p_read_command(uint16_t reg){
    // 保留14位地址，并设置Bit14为读取
    uint16_t cmd = (reg & AS5047P_DATA_MASK)
                   | AS5047P_READ_BIT;

    // 如果低15位包含奇数个1，则Bit15置1
    if (as5047p_parity(cmd) != 0){
        cmd |= AS5047P_PARITY_BIT;
    }

    return cmd;
}


/**
 * @brief 读取AS5047P指定寄存器。
 * @param fd SPI设备文件描述符。
 * @param reg 寄存器地址。
 * @param data 保存读取到的14位有效数据。
 * @return 0成功，-1传输失败，
 *         -2偶校验错误，-3芯片报告错误。
 */
int as5047p_read_register(int fd, uint16_t reg, uint16_t *data){
    uint16_t ignored = 0;
    uint16_t response = 0;

    // 生成目标寄存器读取命令
    uint16_t cmd = as5047p_read_command(reg);

    // 生成读取NOP命令，用于产生下一帧时钟
    uint16_t nop = as5047p_read_command(AS5047P_REG_NOP);

    /* 第一次SPI传输：
     * 发送读取命令。
     * 此时返回的是此前命令的响应，不使用它。
     */
    if (spi_transfer16(fd, cmd, &ignored) < 0){
        return -1;
    }

    // 两次独立传输之间留出片选高电平时间
    delay_us(10);

    /* 第二次SPI传输：
     * 发送NOP，接收目标寄存器的数据。---dummy数据，产生时序，接收真实数据
     */
    if (spi_transfer16(fd, nop, &response) < 0){
        return -1;
    }

    // 检查整个响应帧的偶校验
    if (as5047p_parity(response) != 0){
        printf("[ERROR] Parity error: 0x%04X\n",
               (unsigned)response);
        return -2;
    }

    // 检查Bit14错误标志
    if (response & AS5047P_ERROR_BIT){
        printf("[ERROR] EF set: 0x%04X\n",
               (unsigned)response);
        return -3;
    }

    // 去掉Bit15校验位和Bit14错误位
    *data = response & AS5047P_DATA_MASK;

    return 0;
}

/**
 * @brief 初始化编码器状态。
 * @param state 编码器状态结构体。
 * @return 无。
 */
void encoder_init(encoder_state_t *state){
    if (state == NULL){
        return;
    }

    // 清空全部状态变量
    memset(state, 0, sizeof(*state));
}

/**
 * @brief 一阶低通滤波器。
 * @param input 本次原始转速。
 * @param last_output 上一次滤波结果。
 * @param dt_s 实际采样间隔，单位秒。
 * @return 本次滤波后的转速。
 */
double rpm_filter(double input, double last_output, double dt_s){
    // 根据实际采样周期计算滤波系数
    double alpha = dt_s / (FILTER_TAU + dt_s);

    // 当前输入和历史输出进行加权
    return alpha * input + (1.0 - alpha) * last_output;
}


/**
 * @brief 根据相邻两次绝对角度计算位移和转速。
 * @param state 编码器状态结构体。
 * @param raw 本次14位编码值。
 * @param now_ns CLOCK_MONOTONIC时间戳，单位ns。
 * @return 1表示计算完成；0表示初始化；
 *         负数表示发生错误。
 *
 * @note 相邻两次采样间实际位移必须小于半圈，
 *       否则无法可靠判断跨零点方向。
 */
int encoder_update(encoder_state_t *state, uint16_t raw, uint64_t now_ns){
    if (state == NULL || raw >= ENCODER_CPR){
        return -1;
    }

    // 单圈角度转换
    double angle = (double)raw * 360.0 / ENCODER_CPR;

    /* 第一次采样：
     * 只建立初始角度和时间基准。
     * 由于没有上一次数据，无法计算转速。
     */
    if (!state->initialized){
        state->raw_angle = raw;
        state->last_raw = raw;
        state->last_time_ns = now_ns;

        state->angle_deg = angle;
        state->relative_deg = 0.0;
        state->relative_counts = 0;
        state->rpm = 0.0;

        state->initialized = 1;

        return 0;
    }

    // 计算两次采样间隔
    if (now_ns <= state->last_time_ns){
        return -2;
    }

    uint64_t dt_ns = now_ns - state->last_time_ns;

    // 首先计算未经修正的原始位移
    int32_t delta = (int32_t)raw - (int32_t)state->last_raw;

    // 恰好半圈时，方向无法唯一确定
    if (delta == ENCODER_CPR / 2 ||
        delta == -(ENCODER_CPR / 2)){
        return -3;
    }

    /* 跨零点修正：
     * 如果差值大于半圈，认为发生负向跨零点。
     * 如果差值小于负半圈，认为发生正向跨零点。
     */
    if (delta > ENCODER_CPR / 2){
        delta -= ENCODER_CPR;
    }else if (delta < -(ENCODER_CPR / 2)){
        delta += ENCODER_CPR;
    }

    // 累计相对位移，使用int64_t减少长期溢出风险
    state->relative_counts += delta;

    // 将累计位移转换为相对角度
    state->relative_deg =
        (double)state->relative_counts * 360.0 / ENCODER_CPR;

    /* RPM = 本次增量 / 每圈计数 × 60 / 实际采样秒数
     *
     * dt_ns的单位是纳秒，因此需要乘以1e9。
     */
    state->rpm =
        (double)delta * 60.0 * 1000000000.0 /
        ((double)ENCODER_CPR * (double)dt_ns);

    // 保存本次角度及时间，供下一次计算
    state->raw_angle = raw;
    state->last_raw = raw;
    state->last_time_ns = now_ns;
    state->angle_deg = angle;

    return 1;
}

int encoder_check_diag(int fd){
    uint16_t diag = 0;

    if (as5047p_read_register(fd, AS5047P_REG_DIAAGC, &diag) != 0){
        fprintf(stderr, "Read DIAAGC failed.\n");
        return -1;
    }

    unsigned int agc  = diag & 0xFFU;
    unsigned int lf   = (diag >> 8) & 1U;
    unsigned int cof  = (diag >> 9) & 1U;
    unsigned int magh = (diag >> 10) & 1U;
    unsigned int magl = (diag >> 11) & 1U;

    printf("DIAAGC=0x%04X AGC=%u LF=%u COF=%u MAGH=%u MAGL=%u\n",
           (unsigned)diag, agc, lf, cof, magh, magl);

    // 磁场或内部诊断异常时，不进入正式采样实验|| magl
    if (!lf || cof || magh ){
        fprintf(stderr, "Encoder diagnostic abnormal.\n");
        return -1;
    }

    return 0;
}

