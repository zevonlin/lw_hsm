/**
 * @file example_lw_hsm.c
 * @brief 分层状态机（HSM）设备示例与演示
 *
 * @details
 * 演示状态树 root/off/on/idle/run：子状态冒泡、LCA 切换及共享父状态逻辑。
 * 运行后对照 enter/exit 日志验证 idle↔run 不重复 exit/enter on 等行为。
 * @note Encoding for Chinese Comments :UTF8 (no BOM)
 * @warning 本示例仅用于演示 lw_hsm 的用法，且本例程由LLM生成，未经过充分测试和审查。
 *          请勿直接用于生产环境；在实际应用中请根据具体需求进行适当修改和完善，并进行充分测试以确保正确性和稳定性。
 *
 * @author linzhiwei(zevonlin)
 * @email  zevonlin@gmail.com
 * @date 2026-05-25
 * @version 1.0.0
 *
 * @copyright Copyright (c) 2026 linzhiwei(zevonlin)
 * @license   SPDX-License-Identifier: Apache-2.0
 *
 * @see https://github.com/zevonlin
 *
 * Change Logs:
 * Date           Author       Notes                                      version
 * 2026-05-25     linzhiwei    initial release                            v1.0.0
 */

#include <stdio.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include "lw_hsm.h"

/* 应用事件 ID */
enum {
    EVT_PWR_ON = 1,
    EVT_PWR_OFF,
    EVT_START,
    EVT_STOP,
    EVT_TICK,
    EVT_FAULT
};

/* 应用上下文 */
typedef struct {
    lw_hsm_t *sm;
    int tick_count;
} device_ctx_t;

/* 前向声明各状态对象 */
static lw_hsm_state_t state_root;
static lw_hsm_state_t state_off;
static lw_hsm_state_t state_on;
static lw_hsm_state_t state_idle;
static lw_hsm_state_t state_run;

static void log_enter(lw_hsm_state_t *self, void *ctx);
static void log_exit(lw_hsm_state_t *self, void *ctx);

static void dispatch_evt(lw_hsm_t *sm, int evt_id);
static void print_section(const char *title, const char *expect_note);

/* ---------- root：全局故障，自任意深度冒泡至此 ---------- */

/**
 * @brief root 状态事件处理
 */
static lw_hsm_ret_t root_handler(lw_hsm_state_t *self, void *ctx, const int32_t id, void *data)
{
    device_ctx_t *dc = (device_ctx_t *)ctx;

    (void)self;
    (void)data;

    if (id != EVT_FAULT) {
        return LW_HSM_RET_UNHANDLED;
    }

    printf("[root] FAULT handled (bubbled from child), -> off\n");
    lw_hsm_transition_to_state(dc->sm, &state_off);
    return LW_HSM_RET_HANDLED;
}

/* ---------- off ---------- */

/**
 * @brief off 状态事件处理
 */
static lw_hsm_ret_t off_handler(lw_hsm_state_t *self, void *ctx, const int32_t id, void *data)
{
    device_ctx_t *dc = (device_ctx_t *)ctx;

    (void)self;
    (void)data;

    if (id != EVT_PWR_ON) {
        return LW_HSM_RET_UNHANDLED;
    }

    lw_hsm_transition_to_state(dc->sm, &state_idle);
    return LW_HSM_RET_HANDLED;
}

/* ---------- on：on 子树共享的关机与节拍 ---------- */

/**
 * @brief on 复合状态事件处理（idle/run 的公共逻辑）
 */
static lw_hsm_ret_t on_handler(lw_hsm_state_t *self, void *ctx, const int32_t id, void *data)
{
    device_ctx_t *dc = (device_ctx_t *)ctx;
    lw_hsm_state_t *leaf_state;

    (void)self;
    (void)data;

    if (id == EVT_PWR_OFF) {
        printf("[on ] PWR_OFF handled (bubbled from idle/run), -> off\n");
        lw_hsm_transition_to_state(dc->sm, &state_off);
        return LW_HSM_RET_HANDLED;
    }

    if (id == EVT_TICK) {
        leaf_state = lw_hsm_get_current_state(dc->sm);
        dc->tick_count++;
        printf("[on ] TICK handled for child '%s', tick=%d\n",
               leaf_state != NULL ? leaf_state->name : "?",
               dc->tick_count);
        return LW_HSM_RET_HANDLED;
    }

    return LW_HSM_RET_UNHANDLED;
}

/* ---------- idle：仅负责进入 run ---------- */

/**
 * @brief idle 叶状态事件处理
 */
static lw_hsm_ret_t idle_handler(lw_hsm_state_t *self, void *ctx, const int32_t id, void *data)
{
    device_ctx_t *dc = (device_ctx_t *)ctx;

    (void)self;
    (void)data;

    if (id == EVT_START) {
        lw_hsm_transition_to_state(dc->sm, &state_run);
        return LW_HSM_RET_HANDLED;
    }

    /* TICK / PWR_OFF / FAULT 均交给父状态 on 或 root */
    return LW_HSM_RET_UNHANDLED;
}

/* ---------- run：仅负责退回 idle ---------- */

/**
 * @brief run 叶状态事件处理
 */
static lw_hsm_ret_t run_handler(lw_hsm_state_t *self, void *ctx, const int32_t id, void *data)
{
    device_ctx_t *dc = (device_ctx_t *)ctx;

    (void)self;
    (void)data;

    if (id == EVT_STOP) {
        lw_hsm_transition_to_state(dc->sm, &state_idle);
        return LW_HSM_RET_HANDLED;
    }

    return LW_HSM_RET_UNHANDLED;
}

/**
 * @brief 进入状态时打印日志
 */
static void log_enter(lw_hsm_state_t *self, void *ctx)
{
    (void)ctx;
    printf("-> enter %s\n", self->name);
}

/**
 * @brief 离开状态时打印日志
 */
static void log_exit(lw_hsm_state_t *self, void *ctx)
{
    (void)ctx;
    printf("<- exit  %s\n", self->name);
}

/* 状态对象实例 */
static lw_hsm_state_t state_root = {
    .name = "root",
    .parent = NULL,
    .entry = log_enter,
    .exit = log_exit,
    .handler = root_handler
};

static lw_hsm_state_t state_off = {
    .name = "off",
    .parent = &state_root,
    .entry = log_enter,
    .exit = log_exit,
    .handler = off_handler
};

static lw_hsm_state_t state_on = {
    .name = "on",
    .parent = &state_root,
    .entry = log_enter,
    .exit = log_exit,
    .handler = on_handler
};

static lw_hsm_state_t state_idle = {
    .name = "idle",
    .parent = &state_on,
    .entry = log_enter,
    .exit = log_exit,
    .handler = idle_handler
};

static lw_hsm_state_t state_run = {
    .name = "run",
    .parent = &state_on,
    .entry = log_enter,
    .exit = log_exit,
    .handler = run_handler
};


/**
 * @brief 打印演示段落标题与期望现象说明
 */
static void print_section(const char *title, const char *expect_note)
{
    printf("\n=== %s ===\n", title);
    printf("期望: %s\n", expect_note);
}

/**
 * @brief 分发事件并打印未处理提示
 */
static void dispatch_evt(lw_hsm_t *sm, int evt_id)
{
    lw_hsm_ret_t ret = lw_hsm_dispatch_event(sm, (int32_t)evt_id, NULL);

    if (ret == LW_HSM_RET_UNHANDLED) {
        printf("(event %d: 整条父链均未处理)\n", evt_id);
    }
}

int main(void)
{
    device_ctx_t ctx = { .sm = NULL, .tick_count = 0 };
    lw_hsm_t sm;

#ifdef _WIN32
    /*源文件为 UTF-8；cmd/PowerShell 默认常为 GBK(936)，需与输出编码一致。 */
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif

    ctx.sm = &sm;
    lw_hsm_init(&sm, &state_off, &ctx);
    lw_hsm_start(&sm);

    print_section("上电进入 idle",
                  "exit off；enter on、idle（经 root 为 LCA，需进入 on 复合状态）");
    dispatch_evt(&sm, EVT_PWR_ON);

    print_section("idle 下发 TICK",
                  "无 idle 自有逻辑；冒泡至 on，打印 [on] TICK handled for child 'idle'");
    dispatch_evt(&sm, EVT_TICK);

    print_section("idle -> run",
                  "仅 exit idle、enter run；不应 exit/enter on（LCA=on，父状态保持激活）");
    dispatch_evt(&sm, EVT_START);

    print_section("run 下发 TICK",
                  "冒泡至 on，打印 child='run'");
    dispatch_evt(&sm, EVT_TICK);

    print_section("run 下发 START（非法）",
                  "run/on/root 均不处理，应看到 unhandled 提示");
    dispatch_evt(&sm, EVT_START);

    print_section("run -> idle",
                  "仅 exit run、enter idle；仍不应动 on");
    dispatch_evt(&sm, EVT_STOP);

    print_section("idle 下发 PWR_OFF",
                  "idle 不处理，冒泡至 on；exit idle、on；enter off");
    dispatch_evt(&sm, EVT_PWR_OFF);

    print_section("再次上电后进 run，并触发 FAULT",
                  "run/on 不处理；冒泡至 root；exit run、on；enter off");
    dispatch_evt(&sm, EVT_PWR_ON);
    dispatch_evt(&sm, EVT_START);
    dispatch_evt(&sm, EVT_FAULT);

    return 0;
}
