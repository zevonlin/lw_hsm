/**
 * @file lw_hsm.c
 * @brief 轻量级事件驱动分层状态机（HSM）
 *
 * @details
 * 提供状态切换、事件冒泡及 entry/exit 调度。
 * 无动态内存，依赖调用方静态分配状态对象。
 * @note Encoding for Chinese Comments :UTF8 (no BOM)
 * @warning 当前版本不支持状态树跨树切换（即两状态无共同祖先），调用方应保证状态树结构正确以避免未定义行为。
 *          当前版本不支持嵌套状态切换（即 exit/entry 回调中再次调用 lw_hsm_transition_to_state），调用方应避免此类调用以避免未定义行为。
 *          当前版本对超出 LW_HSM_MAX_DEPTH 的状态树结构未定义行为，调用方应保证状态树深度不超过 LW_HSM_MAX_DEPTH 以避免未定义行为。
 *          当前版本暂未考虑线程安全，调用方应在单线程环境使用或自行添加同步机制以避免竞态条件和未定义行为。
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
#ifndef LW_HSM_H
#define LW_HSM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 状态树最大深度，用于切换路径缓存 */

#ifndef LW_HSM_MAX_DEPTH
#define LW_HSM_MAX_DEPTH  (8U)
#endif

/**
 * @brief 状态机处理结果
 */
typedef enum {
    LW_HSM_RET_HANDLED = 0,    /**< 事件已被消费，停止冒泡 */
    LW_HSM_RET_UNHANDLED,      /**< 当前状态未处理，继续向父状态传递 */
    LW_HSM_RET_IGNORED         /**< 显式忽略（与 HANDLED 等效，语义区分用） */
} lw_hsm_ret_t;

struct lw_hsm_state;

/**
 * @brief 状态“类”：入口、出口、事件处理函数指针
 */
typedef struct lw_hsm_state {
    const char* name;              /**< 调试名称 */
    struct lw_hsm_state *parent;   /**< 父状态，根状态 parent 为 NULL */
    /**
     * @brief 进入状态时调用（自上而下进入子状态时触发）
     * @param self  当前状态对象
     * @param ctx   用户上下文
     */
    void (*entry) (struct lw_hsm_state *self, void* ctx);
	
    /**
     * @brief 离开状态时调用（自下而上退出子状态时触发）
     * @param self  当前状态对象
     * @param ctx   用户上下文
     */
    void (*exit) (struct lw_hsm_state *self, void* ctx);
	
    /**
     * @brief 事件处理（虚函数）
     * @param self  当前状态对象
     * @param ctx   用户上下文
     * @param id    事件标识，由应用自定义枚举
     * @param data  可选载荷指针，可为 NULL
     * @return LW_HSM_RET_HANDLED 已处理；LW_HSM_RET_UNHANDLED 交给父状态
     */
    lw_hsm_ret_t (*handler) (struct lw_hsm_state *self, void* ctx, const int32_t id, void* data);

} lw_hsm_state_t;


/**
 * @brief 状态机实例
 */
typedef struct {
    lw_hsm_state_t* current;   /**< 当前活动状态（叶或复合子状态） */
    void* ctx;                 /**< 用户上下文，贯穿 entry/exit/handler */
    int transitioning;         /**< 非 0 表示正在执行状态切换，禁止嵌套切换 */
} lw_hsm_t;

/**
 * @brief 静态初始化状态机（无动态内存）
 * @param state_machine   状态机实例存储（调用方分配）
 * @param initial_state   初始活动状态,指向最终叶状态,否则 lw_hsm_start 将丢失
 * @param context         用户上下文，可为 NULL
 */
void lw_hsm_init (lw_hsm_t* sm, lw_hsm_state_t* initial_state, void* context);

/**
 * @brief 启动状态机：从 current 到根的路径上依次 entry
 * @param state_machine  已 lw_hsm_init 的状态机
 */
void lw_hsm_start (lw_hsm_t* sm);


/**
 * @brief 分发事件：自 current 向 parent 链冒泡直至 HANDLED
 * @param state_machine  状态机
 * @param id             事件标识
 * @param data           可选载荷指针，可为 NULL
 * @return 最终处理结果；若整条链均未处理则返回 LW_HSM_RET_UNHANDLED
 */
lw_hsm_ret_t lw_hsm_dispatch_event (lw_hsm_t* sm, const int32_t id, void* data);

/**
 * @brief 切换到目标状态（自动计算 LCA，执行 exit/entry）
 * @param state_machine  状态机
 * @param target_state   目标活动状态
 * @note 切换过程中 sm->current 在全部 exit/entry 完成后才更新；
 *       若在 entry/exit 内再次调用本函数，将静默忽略（重入保护）。
 *       切换过程中不宜调用 lw_hsm_dispatch_event，否则 current 与真实层次不一致。
 */
void lw_hsm_transition_to_state (lw_hsm_t* sm, lw_hsm_state_t* target_state);

/**
 * @brief 查询当前活动状态
 * @param state_machine  状态机
 * @return 当前状态指针
 */
lw_hsm_state_t* lw_hsm_get_current_state (const lw_hsm_t* sm);

/**
 * @brief 判断 state 是否为 ancestor 的祖先（含自身）
 * @param ancestor  祖先候选
 * @param state     待测状态
 * @return 1 是祖先或同一状态；0 否
 */
int lw_hsm_is_ancestor_of (const lw_hsm_state_t* ancestor, const lw_hsm_state_t* state);

#ifdef __cplusplus
}
#endif

#endif /* LW_HSM_H */

