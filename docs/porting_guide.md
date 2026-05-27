# LW-EBUS移植说明


---



| 日期 | 作者 | 说明 |
| :---: | :---: | --- |
| 2026.05.24 | zevonlin | 移植说明初版 |
| | | |


## 移植方式:
所需移植的文件内容位于`/src`文件夹内

```c
── src/                                # 框架核心源码目录
│   ├── lw-ebus.h                       # 核心类型定义与接口定义（应用层仅需包含此文件）
│   └── lw-ebus.c                       # 核心框架实现
```



其中,移植文件位于`lw-ebus.h`,需定义如下内容:



### 文件裁剪
对于文件来说有如下内容需要裁剪,以下宏仅有0与1可选项,0标识关闭,1标识开启

```c
#define lw_ebus_rtos          1
```

+ `lw_ebus_rtos`:当设备框架运行在多线程系统内部时,需要打开该宏以避免设备框架的相关函数出现线程并行冲突.



### 接口适配


在rtos中,有如下函数需要适配

```c
#if lw_ebus_rtos
#define lw_ebus_lock(lock)    
#define lw_ebus_unlock(lock)  
#else
#define lw_ebus_lock(lock)    ((void)0)
#define lw_ebus_unlock(lock)  ((void)0)
#endif
```
`lw_ebus_lock`:获取一把互斥锁,实际使用时可根据需求自行更换为任何获取锁的方式,仅需注意锁的初始化需自行实现.

`lw_ebus_unlock`:释放一把互斥锁,实际使用时可根据需求自行更换为任何获取锁的方式,仅需注意锁的初始化需自行实现.



## 调用方式
当接口文件适配完成后即可完成移植,仅需调用`lw_ebus.h`头文件便可开启框架使用.




