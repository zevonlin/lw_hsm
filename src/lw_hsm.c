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

#include "lw_hsm.h"

/**
 * @brief 自 state 沿 parent 向上收集祖先链（含 state）
 * @param state       起点状态
 * @param stop_state  停止状态（不含）；NULL 表示收集至根
 * @param path        输出数组；path[0] 为叶侧，path[depth-1] 靠近 stop/根
 * @param out_depth   输出链长度
 * @return 1 成功；0 参数无效或超出 LW_HSM_MAX_DEPTH
 */
static int lw_hsm_collect_ancestor_path (lw_hsm_state_t* state,lw_hsm_state_t* stop_state,lw_hsm_state_t** path,size_t* out_depth)
{
    size_t depth = 0U;
    if (state == NULL || path == NULL || out_depth == NULL) {
        return 0;
    }
    while (state != NULL && state != stop_state) {
        if (depth >= LW_HSM_MAX_DEPTH) {
            return 0;
        }
        path [depth] = state;
        depth++;
        state = state->parent;
    }
    *out_depth = depth;
    return 1;
}

/**
 * @brief 自 from_state 向上收集至 stop_state（不含 stop_state）的路径，再自上而下 entry
 * @param state_machine  状态机实例
 * @param from_state     路径起点（含）
 * @param stop_state     路径终点（不含）；为 NULL 时收集至根
 */
static void lw_hsm_invoke_entry_along_path (lw_hsm_t* sm,lw_hsm_state_t* from_state,lw_hsm_state_t* stop_state)
{
    lw_hsm_state_t* state_path [LW_HSM_MAX_DEPTH];
    size_t path_depth;
    size_t index;
    if (lw_hsm_collect_ancestor_path (from_state, stop_state, state_path, &path_depth) == 0) {
        /* 超出 LW_HSM_MAX_DEPTH 时放弃 entry*/
        return;
    }
    /* 从根到叶依次 entry */
    for (index = path_depth; index > 0U; index--) {
        lw_hsm_state_t* state_to_enter = state_path [index - 1U];
        if (state_to_enter->entry != NULL) {
            state_to_enter->entry (state_to_enter, sm->ctx);
        }
    }
}

void lw_hsm_init (lw_hsm_t* sm, lw_hsm_state_t* initial_state, void* context)
{
    if (sm == NULL || initial_state == NULL) {
        return;
    }
    sm->current = initial_state;
    sm->ctx = context;
    sm->transitioning = 0;
}

void lw_hsm_start (lw_hsm_t* sm)
{
    if (sm == NULL || sm->current == NULL) {
        return;
    }
    /* 从 current 到根的路径上依次 entry */
    lw_hsm_invoke_entry_along_path (sm, sm->current, NULL);
}

lw_hsm_ret_t lw_hsm_dispatch_event (lw_hsm_t* sm, const int32_t id, void* data)
{
    lw_hsm_state_t* curr_state;
    if (sm == NULL || sm->current == NULL) {
        return LW_HSM_RET_UNHANDLED;
    }
    /* 事件冒泡：当前状态 -> 父 -> ... -> 根 */
    for (curr_state = sm->current; curr_state != NULL; curr_state = curr_state->parent) {
        lw_hsm_ret_t handler_result;
        if (curr_state->handler == NULL) {
            continue;
        }
        handler_result = curr_state->handler (curr_state, sm->ctx, id, data);
        if (handler_result != LW_HSM_RET_UNHANDLED) {
            return handler_result;
        }
    }
    return LW_HSM_RET_UNHANDLED;
}

void lw_hsm_transition_to_state (lw_hsm_t* sm, lw_hsm_state_t* target_state)
{
    lw_hsm_state_t* path_src [LW_HSM_MAX_DEPTH];
    lw_hsm_state_t* path_tgt [LW_HSM_MAX_DEPTH];
    size_t depth_src;
    size_t depth_tgt;
    size_t index_src;
    size_t index_tgt;
    size_t index;
	
    if (sm == NULL || target_state == NULL || sm->current == target_state) {
        return;
    }

    /*
     * 重入保护：exit/entry 回调中若再次切换，会导致路径与 current 不一致。
     */
    if (sm->transitioning != 0) {
        return;
    }
    sm->transitioning = 1;

    /**
     * 两次 parent 链收集；路径数组同时用于 LCA、exit、entry。
     * path[*][0] 为叶侧，path[*][depth-1] 靠近根。
     */
    if (lw_hsm_collect_ancestor_path (sm->current, NULL, path_src, &depth_src) == 0 ||
            lw_hsm_collect_ancestor_path (target_state, NULL, path_tgt, &depth_tgt) == 0) {
        sm->transitioning = 0;
        return;
    }

    /* 从根侧向前对齐，退出后 index_* 指向 LCA 在各自路径中的下标 */
    index_src = depth_src;
    index_tgt = depth_tgt;
    while (index_src > 0U && index_tgt > 0U &&
            path_src [index_src - 1U] == path_tgt [index_tgt - 1U]) {
        index_src--;
        index_tgt--;
    }

    /* 若 while 循环一次未进，说明两路径的根节点不同，视为不在同一状态树 */
    if (index_src == depth_src && index_tgt == depth_tgt &&
            depth_src > 0U && depth_tgt > 0U) {
        sm->transitioning = 0;
        return;
    }

    /* exit：path_src[0 .. index_src-1]，叶侧优先 */
    for (index = 0U; index < index_src; index++) {
        if (path_src [index]->exit != NULL) {
            path_src [index]->exit (path_src [index], sm->ctx);
        }
    }

    /* entry：path_tgt[0 .. index_tgt-1]，靠近根侧优先 */
    for (index = index_tgt; index > 0U; index--) {
        if (path_tgt [index - 1U]->entry != NULL) {
            path_tgt [index - 1U]->entry (path_tgt [index - 1U], sm->ctx);
        }
    }
    sm->current = target_state;
    sm->transitioning = 0;
}

lw_hsm_state_t* lw_hsm_get_current_state (const lw_hsm_t* sm)
{
    if (sm == NULL) {
        return NULL;
    }
    return sm->current;
}

int lw_hsm_is_ancestor_of (const lw_hsm_state_t* ancestor, const lw_hsm_state_t* state)
{
    const lw_hsm_state_t* curr_state;
    if (ancestor == NULL || state == NULL) {
        return 0;
    }
    /* 沿 parent 链向上查找 ancestor */
    for (curr_state = state; curr_state != NULL; curr_state = curr_state->parent) {
        if (curr_state == ancestor) {
            return 1;
        }
    }
    return 0;
}

