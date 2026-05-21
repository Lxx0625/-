/**
 * @file  main_patch.c
 * @brief 在原 main.c 基础上，增加 UART_DMA 调用的补丁示例
 *        将下面标注的代码段合并到 main.c 对应位置即可
 */

/* ── 1. 在文件顶部 includes 区域添加 ── */
#include "uart_dma.h"      /* 新增 */

/* ── 2. 在 main() 初始化段，GPIO_Config() 之后添加 ── */
// UART_DMA_Init();         /* 新增：串口+DMA初始化 */

/* ── 3. 将 while(1) 中的采样块替换为以下内容 ── */
/*
    if ((g_tick_ms - g_last_sample) >= SAMPLE_PERIOD_MS)
    {
        g_last_sample = g_tick_ms;
        Sample_AllSensors();
        Determine_WorkMode();
        Update_Energy();

        // ★ 新增：将采集到的数据通过串口上传到 PC
        UART_SendFrame(
            g_sys.wind_speed,
            g_sys.teng_voltage, g_sys.teng_current, g_sys.teng_power,
            g_sys.emg_voltage,  g_sys.emg_current,  g_sys.emg_power,
            g_sys.total_power,  g_sys.work_mode,
            g_sys.teng_energy_wh, g_sys.emg_energy_wh
        );
    }
*/

/* ── 4. oledfont.h 获取方式 ──
 *
 * 方法一（推荐）: 从正点原子/野火例程复制
 *   路径: 任意 STM32 OLED 例程 -> HARDWARE/OLED/oledfont.h
 *   需要包含: asc2_0806[][], asc2_1206[][], asc2_1608[][]
 *
 * 方法二: 使用以下精简字库（仅6x8，够用于本项目）
 *   从 GitHub 搜索: "stm32 ssd1306 oledfont"
 *   典型仓库: https://github.com/hal-xxx/stm32-oled
 *
 * 方法三: 在线字模工具生成
 *   http://www.zzzmaker.com/fontMaker/
 *   选择: ASCII, 宽6 高8, 逐列扫描, C数组格式
 */
