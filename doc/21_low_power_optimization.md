# FreeRTOS Tickless 低功耗模式深度解析

> **适用环境**: STM32F407 @168MHz, FreeRTOS V10.3.1  
> **项目对照**: `os/rtos/source/port.c`, `os/rtos/source/tasks.c`, `os/app/wand/Task/src/task_idle_stop.c`  
> **作者**: Roo

---

## 目录

1. [为什么需要 Tickless？](#1-为什么需要-tickless)
2. [Tickless 的核心原理](#2-tickless-的核心原理)
3. [完整调用链路](#3-完整调用链路)
4. [vPortSuppressTicksAndSleep 逐段解剖](#4-vportsuppressticksandsleep-逐段解剖)
5. [究竟谁在计时？](#5-究竟谁在计时)
6. [功耗实测数据](#6-功耗实测数据)
7. [你项目中的三级省电体系](#7-你项目中的三级省电体系)
8. [常见陷阱与 FAQ](#8-常见陷阱与-faq)

---

## 1. 为什么需要 Tickless？

### 1.1 标准 FreeRTOS 的心跳问题

在标准配置中，系统依赖一个周期性的时基中断（通常由 Cortex-M 的 SysTick 定时器产生，默认每 **1ms** 一次）。这个中断有两个核心作用：

- **驱动调度器**：让内核知道时间已经过去了一个 tick，从而可以检查是否有阻塞的任务到期，是否需要进行任务切换。
- **提供时间基准**：`vTaskDelay()`、`xTaskGetTickCount()` 等 API 的功能都基于此。

**致命缺点**：当所有应用任务都处于阻塞状态（即系统空闲）时，**这个周期性中断依然会不断地唤醒 CPU**。CPU 被唤醒后，发现无事可做，又进入空闲循环。这种频繁的、无意义的唤醒-睡眠切换会白白消耗大量电能。

### 1.2 人的直觉

假设你躺在床上睡觉：

| 场景        | 行为                                                       | 能耗       |
| ----------- | ---------------------------------------------------------- | ---------- |
| 无 Tickless | 每隔 1 分钟闹钟响一次，你爬起来看一眼没事，躺下            | 根本睡不着 |
| 有 Tickless | 算好下一次该起床的时间，定一个一次性闹钟，一觉睡到那个时间 | 睡得很香   |

**Tickless 解决的就是这个"没事瞎醒"的问题。**

---

## 2. Tickless 的核心原理

### 2.1 工作流程

```
检测空闲状态
    ↓
计算最大休眠时间 (xExpectedIdleTime)
    ↓
┌─ 如果空闲时间足够长 ──────────────────────────┐
│  1. 停止周期性 tick 中断                        │
│  2. 配置一次性唤醒源（放大 SysTick LOAD 或 LPTIM）│
│  3. 执行 __WFI() → CPU 进入睡眠                │
└───────────────────────────────────────────────┘
    ↓
被唤醒（预期时间到期 或 外部中断）
    ↓
补偿跳过的 Ticks → vTaskStepTick(n)
    ↓
继续正常调度
```

### 2.2 三个关键步骤

**Step 1：检测空闲 + 计算能睡多久**

由 `prvGetExpectedIdleTime()` 完成（`tasks.c` line 2133~2191）：

```c
static TickType_t prvGetExpectedIdleTime( void )
{
    // 守卫条件：必须是空闲任务在跑
    if( pxCurrentTCB->uxPriority > tskIDLE_PRIORITY )
        return 0;

    // 如果有其他空闲优先级的任务在 Ready 列表，不能睡
    if( listCURRENT_LIST_LENGTH( &pxReadyTasksLists[ tskIDLE_PRIORITY ] ) > 1 )
        return 0;

    // 如果有更高优先级的任务就绪（协作调度时），不能睡
    if( uxHigherPriorityReadyTasks )
        return 0;

    // 核心：距离最近的唤醒事件还有多少 tick
    return xNextTaskUnblockTime - xTickCount;
}
```

**核心逻辑**：`xNextTaskUnblockTime` 是延迟队列中**最早要唤醒的任务**的 tick 值，减去当前 `xTickCount`，就是**能安全睡眠的最大时间**。

**Step 2：进入低功耗**

`portSUPPRESS_TICKS_AND_SLEEP(xExpectedIdleTime)` 由平台相关代码实现（`port.c`）。它会：

1. 停止 SysTick 的计数器/中断
2. 重新计算 SysTick 的 `LOAD` 值，将其放大
3. 执行 `__WFI()` 指令

**Step 3：唤醒后补偿**

`vTaskStepTick(xTicksToJump)` — 一次性将 `xTickCount` 向前跳 `xTicksToJump` 个 tick，**不触发 tick hook，不检查延迟队列**，仅仅补偿时间基数。

---

## 3. 完整调用链路

### 3.1 从空闲任务出发

```
prvIdleTask()
  │
  ├─ prvCheckTasksWaitingTermination()     // 清理已删除的任务
  │
  ├─ prvGetExpectedIdleTime()              // 计算能睡多久
  │
  ├─ if (xExpectedIdleTime >= configEXPECTED_IDLE_TIME_BEFORE_SLEEP)
  │     │
  │     ├─ vTaskSuspendAll()               // ★ 挂起调度器
  │     │
  │     ├─ prvGetExpectedIdleTime()        // ★ 重算（更精确）
  │     │
  │     ├─ configPRE_SUPPRESS_TICKS_AND_SLEEP_PROCESSING()
  │     │
  │     ├─ portSUPPRESS_TICKS_AND_SLEEP()  // ★★★ 核心
  │     │     │
  │     │     ├─ 停 SysTick
  │     │     ├─ 计算新的 LOAD 值
  │     │     ├─ 关中断 (cpsid i)
  │     │     ├─ eTaskConfirmSleepModeStatus()  // 二次确认
  │     │     ├─ 设置 LOAD, 重启 SysTick
  │     │     ├─ configPRE_SLEEP_PROCESSING()
  │     │     ├─ __WFI()                  // ★ 进入 SLEEP
  │     │     ├─ configPOST_SLEEP_PROCESSING()
  │     │     ├─ 唤醒后判断 COUNTFLAG
  │     │     ├─ 计算实际睡眠 ticks
  │     │     ├─ vTaskStepTick()          // ★ 补偿时间
  │     │     └─ 恢复 SysTick LOAD
  │     │
  │     └─ xTaskResumeAll()               // ★ 恢复调度器
  │
  └─ 继续 idle 循环
```

### 3.2 你的项目配置

在 `FreeRTOSConfig.h` 中：

```c
#define configUSE_TICKLESS_IDLE                1    // 启用 Tickless
#define configEXPECTED_IDLE_TIME_BEFORE_SLEEP  2    // 空闲 2ms 以上才进入
```

---

## 4. vPortSuppressTicksAndSleep 逐段解剖

这个函数是 Tickless 最核心的部分（`port.c`），我把它拆成 **6 个阶段**。

### Phase A：限制睡眠时间 + 停掉 SysTick

```c
// 防止溢出（SysTick 是 24 位计数器，最大值 ≈ 16,777,215）
if( xExpectedIdleTime > xMaximumPossibleSuppressedTicks )
    xExpectedIdleTime = xMaximumPossibleSuppressedTicks;

// 停掉 SysTick 计数器（ENABLE 位清零）
portNVIC_SYSTICK_CTRL_REG &= ~portNVIC_SYSTICK_ENABLE_BIT;
```

**Q：为什么不是只关中断？**  
A：需要读取 `VAL` 寄存器的值来计算重装载值，停掉计数器确保在计算期间 `VAL` 不会变化。

### Phase B：计算重装载值

```c
// 当前剩余计数值 + (每个 tick 的计数值) × (剩下的 tick 数 - 1)
ulReloadValue = portNVIC_SYSTICK_CURRENT_VALUE_REG
              + ( ulTimerCountsForOneTick * ( xExpectedIdleTime - 1UL ) );

// 减去补偿值（防止进/出睡眠的开销导致时间算多）
if( ulReloadValue > ulStoppedTimerCompensation )
    ulReloadValue -= ulStoppedTimerCompensation;
```

**为什么 -1？**  
代码执行到这一行时，已经消耗了**当前的 partial tick** 的一部分。-1 表示从**下一个完整 tick 开始**计算睡眠长度。

**数值示例**（假设：1 tick = 1ms, `ulTimerCountsForOneTick = 1000`, `xExpectedIdleTime = 10`）：

```
当前 VAL = 500（当前 tick 还剩 500 个计数值就结束）
ulReloadValue = 500 + 1000 × (10 - 1) = 9500
```

这意味着 SysTick 需要从 0 计数到 9500 才溢出，对应 9.5ms 的睡眠。

### Phase C：关中断 + 二次确认

```c
__asm volatile( "cpsid i" ::: "memory" );  // 关中断（PRIMASK）

if( eTaskConfirmSleepModeStatus() == eAbortSleep ) {
    // 恢复 SysTick 正常运行
    portNVIC_SYSTICK_LOAD_REG = portNVIC_SYSTICK_CURRENT_VALUE_REG;
    portNVIC_SYSTICK_CTRL_REG |= portNVIC_SYSTICK_ENABLE_BIT;
    portNVIC_SYSTICK_LOAD_REG = ulTimerCountsForOneTick - 1UL;
    __asm volatile( "cpsie i" ::: "memory" );
    return;  // 中止睡眠
}
```

`eTaskConfirmSleepModeStatus()` 检查三个条件：

1. **`xPendingReadyList` 非空** → 有任务在调度器挂起期间被 ISR 就绪
2. **`xYieldPending` 为 TRUE** → 有挂起的上下文切换
3. **所有任务都在 Suspended 列表** → 可进入深度睡眠（`eNoTasksWaitingTimeout`）

### Phase D：设置新重装载值 + 执行 WFI

```c
// 设置新的、放大了的重装载值
portNVIC_SYSTICK_LOAD_REG = ulReloadValue;
portNVIC_SYSTICK_CURRENT_VALUE_REG = 0UL;
portNVIC_SYSTICK_CTRL_REG |= portNVIC_SYSTICK_ENABLE_BIT;

// 用户预处理钩子（可在此关闭外设时钟等）
configPRE_SLEEP_PROCESSING( xModifiableIdleTime );

if( xModifiableIdleTime > 0 )
    __asm volatile( "wfi" );   // ★ 进入睡眠！

// 醒来后的处理
configPOST_SLEEP_PROCESSING( xExpectedIdleTime );
```

**关键理解**：SysTick 并没有被完全关闭，而是被重启了。但 `LOAD` 被设成了一个很大的值（`ulReloadValue`），所以：

- SysTick 的计数器 `VAL` 从 0 开始向上计数
- 需要走完 `ulReloadValue` 步才会溢出
- 但可能被外部中断**提前唤醒**

### Phase E：醒来后判断唤醒源

这是整个函数最精妙的部分：

```c
// 重新彻底停掉 SysTick（清除可能悬起的标志位）
portNVIC_SYSTICK_CTRL_REG = ( portNVIC_SYSTICK_CLK_BIT | portNVIC_SYSTICK_INT_BIT );

if( ( portNVIC_SYSTICK_CTRL_REG & portNVIC_SYSTICK_COUNT_FLAG_BIT ) != 0 ) {
    // ── 情况 1：SysTick 到期唤醒 ──
    // COUNTFLAG 置位 → 计数器已经溢出并回绕
    ulCalculatedLoadValue = ( ulTimerCountsForOneTick - 1UL )
                          - ( ulReloadValue - portNVIC_SYSTICK_CURRENT_VALUE_REG );
    // 防溢出保护
    if( ulCalculatedLoadValue < ulStoppedTimerCompensation || ... )
        ulCalculatedLoadValue = ulTimerCountsForOneTick - 1UL;

    portNVIC_SYSTICK_LOAD_REG = ulCalculatedLoadValue;
    ulCompleteTickPeriods = xExpectedIdleTime - 1UL;  // 睡了完整的预期时间
}
else {
    // ── 情况 2：外部中断提前唤醒 ──
    ulCompletedSysTickDecrements = ( xExpectedIdleTime * ulTimerCountsForOneTick )
                                  - portNVIC_SYSTICK_CURRENT_VALUE_REG;
    ulCompleteTickPeriods = ulCompletedSysTickDecrements / ulTimerCountsForOneTick;

    portNVIC_SYSTICK_LOAD_REG = ( ( ulCompleteTickPeriods + 1UL )
                                * ulTimerCountsForOneTick ) - ulCompletedSysTickDecrements;
}
```

#### 两种唤醒路径对比

| 情况                 | 条件           | COUNTFLAG | ulCompleteTickPeriods   |
| -------------------- | -------------- | --------- | ----------------------- |
| **按预期 tick 唤醒** | SysTick 溢出   | 置位 (1)  | `xExpectedIdleTime - 1` |
| **外部中断提前唤醒** | SysTick 未溢出 | 清零 (0)  | 根据 VAL 反推实际值     |

**为什么 tick 唤醒时要 -1？**  
因为 SysTick 中断已经在 PendSV 中悬起，会立即执行 `xTaskIncrementTick()` 增加一次 tick。所以 `vTaskStepTick` 只需要补 `xExpectedIdleTime - 1`，**避免重复计算**。

### Phase F：调用 vTaskStepTick 补偿时间

```c
portNVIC_SYSTICK_CURRENT_VALUE_REG = 0UL;
portNVIC_SYSTICK_CTRL_REG |= portNVIC_SYSTICK_ENABLE_BIT;

vTaskStepTick( ulCompleteTickPeriods );    // ★ 一次性补偿

portNVIC_SYSTICK_LOAD_REG = ulTimerCountsForOneTick - 1UL;  // 恢复正常 LOAD
```

`vTaskStepTick()` 的实现（`tasks.c` line 2596~2604）：

```c
void vTaskStepTick( const TickType_t xTicksToJump )
{
    configASSERT( ( xTickCount + xTicksToJump ) <= xNextTaskUnblockTime );
    xTickCount += xTicksToJump;
}
```

**不做的事**：

- ❌ 不调用 `vApplicationTickHook()`
- ❌ 不检查延迟队列
- ✅ **仅仅**原子地增加 `xTickCount`

检查延迟队列由谁做？  
→ 恢复调度器后，`xTaskResumeAll()` 处理 `xPendedTicks`  
→ 紧接着 SysTick 中断进来执行 `xTaskIncrementTick()`

---

## 5. 究竟谁在计时？

这是被问到最多的问题：**"SysTick 都关了，谁在计时？"**

### 5.1 浅度睡眠（Sleep Mode）— 你项目中的 Tickless

```c
// 进入低功耗前——不是完全关掉，而是重新配置
SysTick->CTRL &= ~SysTick_CTRL_ENABLE_BIT;  // 停计数器
// ... 计算 ulReloadValue ...
SysTick->LOAD = ulReloadValue;               // 设为一个很大的值
SysTick->VAL  = 0;
SysTick->CTRL |= SysTick_CTRL_ENABLE_BIT;    // 重启计数器
__WFI();                                     // CPU 核心停
```

**答案**：**SysTick 计数器仍然在跑**，只不过这次它的"闹钟"被调慢了。

- `LOAD` 从正常的 `999`（1ms）变成了 `9500`（9.5ms）
- `VAL` 寄存器仍然在递减
- CPU 核心功耗：~58mA → ~27mA ⬇️
- SysTick 计数器功耗：~0.2mA（可忽略不计）

醒来后，通过读取 `VAL` 的变化反推实际经过了多少个 tick：

```
实际经过 ticks = (预期值 × 每 tick 步数 - 当前 VAL) / 每 tick 步数
```

### 5.2 深度睡眠（Stop/Standby Mode）— 你项目中的 15 秒超时

对于需要进入深度睡眠的应用，主时钟（HCLK）会被关闭，SysTick 因为失去时钟源而完全停止工作。此时必须使用独立的低功耗定时器（LPTIM）。

你的 `vApplicationIdleHook`（`task_idle_stop.c`）正是这种实现：

```c
SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;  // 完全关闭 SysTick
SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;         // 清除挂起位
LowPower_PrepareGPIO();                      // GPIO 全设为模拟模式
HAL_PWR_EnterSTOPMode(...);                  // 进入 STOP
// 唤醒后...
SystemClock_Config();                        // 重新初始化时钟
SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk;    // 恢复 SysTick
```

    ulCompleteTickPeriods = xExpectedIdleTime - 1UL;  // 睡了完整的预期时间

}
else {
// ── 情况 2：外部中断提前唤醒 ──
ulCompletedSysTickDecrements = ( xExpectedIdleTime \* ulTimerCountsForOneTick ) - portNVIC_SYSTICK_CURRENT_VALUE_REG;
ulCompleteTickPeriods = ulCompletedSysTickDecrements / ulTimerCountsForOneTick;

    portNVIC_SYSTICK_LOAD_REG = ( ( ulCompleteTickPeriods + 1UL )
                                * ulTimerCountsForOneTick ) - ulCompletedSysTickDecrements;

}

````

#### 两种唤醒路径对比

| 情况 | 条件 | COUNTFLAG | ulCompleteTickPeriods |
|------|------|-----------|----------------------|
| **按预期 tick 唤醒** | SysTick 溢出 | 置位 (1) | `xExpectedIdleTime - 1` |
| **外部中断提前唤醒** | SysTick 未溢出 | 清零 (0) | 根据 VAL 反推实际值 |

**为什么 tick 唤醒时要 -1？**
因为 SysTick 中断已经在 PendSV 中悬起，会立即执行 `xTaskIncrementTick()` 增加一次 tick。所以 `vTaskStepTick` 只需要补 `xExpectedIdleTime - 1`，**避免重复计算**。

### Phase F：调用 vTaskStepTick 补偿时间

```c
portNVIC_SYSTICK_CURRENT_VALUE_REG = 0UL;
portNVIC_SYSTICK_CTRL_REG |= portNVIC_SYSTICK_ENABLE_BIT;

vTaskStepTick( ulCompleteTickPeriods );    // ★ 一次性补偿

portNVIC_SYSTICK_LOAD_REG = ulTimerCountsForOneTick - 1UL;  // 恢复正常 LOAD
````

`vTaskStepTick()` 的实现（`tasks.c` line 2596~2604）：

```c
void vTaskStepTick( const TickType_t xTicksToJump )
{
    configASSERT( ( xTickCount + xTicksToJump ) <= xNextTaskUnblockTime );
    xTickCount += xTicksToJump;
}
```

**不做的事**：

- ❌ 不调用 `vApplicationTickHook()`
- ❌ 不检查延迟队列
- ✅ **仅仅**原子地增加 `xTickCount`

检查延迟队列由谁做？  
→ 恢复调度器后，`xTaskResumeAll()` 处理 `xPendedTicks`  
→ 紧接着 SysTick 中断进来执行 `xTaskIncrementTick()`

---

## 5. 究竟谁在计时？

这是被问到最多的问题：**"SysTick 都关了，谁在计时？"**

### 5.1 浅度睡眠（Sleep Mode）— 你项目中的 Tickless

```c
// 进入低功耗前——不是完全关掉，而是重新配置
SysTick->CTRL &= ~SysTick_CTRL_ENABLE_BIT;  // 停计数器
// ... 计算 ulReloadValue ...
SysTick->LOAD = ulReloadValue;               // 设为一个很大的值
SysTick->VAL  = 0;
SysTick->CTRL |= SysTick_CTRL_ENABLE_BIT;    // 重启计数器
__WFI();                                     // CPU 核心停
```

**答案**：**SysTick 计数器仍然在跑**，只不过这次它的"闹钟"被调慢了。

- `LOAD` 从正常的 `999`（1ms）变成了 `9500`（9.5ms）
- `VAL` 寄存器仍然在递减
- CPU 核心功耗：~58mA → ~27mA ⬇️
- SysTick 计数器功耗：~0.2mA（可忽略不计）

醒来后，通过读取 `VAL` 的变化反推实际经过了多少个 tick：

```
实际经过 ticks = (预期值 × 每 tick 步数 - 当前 VAL) / 每 tick 步数
```

### 5.2 深度睡眠（Stop/Standby Mode）— 你项目中的 15 秒超时

对于需要进入深度睡眠的应用，主时钟（HCLK）会被关闭，SysTick 因为失去时钟源而完全停止工作。此时必须使用独立的低功耗定时器（LPTIM）。

你的 `vApplicationIdleHook`（`task_idle_stop.c`）正是这种实现：

```c
SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;  // 完全关闭 SysTick
SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;         // 清除挂起位
LowPower_PrepareGPIO();                      // GPIO 全设为模拟模式
HAL_PWR_EnterSTOPMode(...);                  // 进入 STOP
// 唤醒后...
SystemClock_Config();                        // 重新初始化时钟
SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk;    // 恢复 SysTick
```

### 5.3 两种方案对比

| 特性         | Sleep (Tickless)          | Stop (你的 IdleHook)     |
| ------------ | ------------------------- | ------------------------ |
| SysTick 状态 | **计数器运行，中断停**    | **完全关闭**             |
| CPU 核心     | 停钟                      | 停电                     |
| 唤醒源       | SysTick 溢出 / 外部中断   | 外部中断（你配的 EXTI4） |
| 唤醒延迟     | **~5 个 CPU 周期** (立即) | **数百 μs** (重锁 PLL)   |
| 典型电流     | **~27 mA**                | **~2.5 mA**              |
