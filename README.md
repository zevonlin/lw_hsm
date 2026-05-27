## LW-HSM简介
---

## 设计理念：
lw-hsm 是一款轻量无依赖的事件驱动分层状态机，核心设计原则为极致轻量化与高可移植性。
模块资源占用低，可无缝适配裸机（单线程）与 RTOS（多线程）开发场景。  

## 设备框架：
lw-hsm支持事件发布，事件冒泡与LCA状态切换。
该架构为轻量级架构，实现方式简洁可控，利于移植，大幅降低产品全生命周期的迭代维护成本。

## 文件框架:
```c
lw-hsm/
├── README.md                           # 项目简介
├── ChangeLog.md                        # 修改日志
│
├── LICENSE                             # 开源协议
│
├── docs/                               # 文档目录（根据维护情况可能为空）
│   ├── png/                            # 文档图片
│   ├── porting_guide.md                # 移植指南（裸机/RTOS适配）
│   ├── core_api.md                     # API 参考文档
│
├── src/                                # 框架核心源码目录
│   ├── lw-hsm.h                        # 核心类型定义与接口定义（应用层仅需包含此文件）
│   └── lw-hsm.c                       # 核心框架实现
│
├── port/                               # 平台移植参考目录
│
└── examples/                           # 示例工程目录
    └── usage/                          # 使用示例工程
        └── demo.c                      # 使用示例
```

## 支持设备：
该框架为通用框架,允许移植在任何C语言开发环境中。

## 建议与注意事项：
+ V1.0.0 版本暂未考虑线程安全。
+ 文件中文注释格式默认为UTF8 (no BOM)

## 相关信息：
```c
@module name  :lw_hsm
@author       :zevonlin@gmail.com
@date         :2026-05-25
@note         :lw->Light Weight
@see          :https://github.com/zevonlin
@main Version :v1.0.0
```



