# Godox V860II-S Enhanced · 极简版

面向 Sony α7C II 热靴单灯拍摄。只提供一套操作，不设 Lite/Pro 切换或新增高级菜单。

**已完成 V1.7 原包只读核查、C99 输入适配和 AVR 可重定位目标编译。尚未接入实机，不能刷写。**

| 操作 | 行为 | 模拟器输入 |
| --- | --- | --- |
| 开机 | 进入 TTL，恢复上次补偿，首次为 0 EV | r |
| 转拨轮 | TTL 调补偿，M 调功率，每格 1/3 档 | + 或 - |
| 双击 SET | TTL 下归零，再双击恢复。重新拨动后取消临时恢复 | d |
| 短按 MODE | TTL 与 M 互切，各自保留本次开机的数值 | m |

主界面只突出当前值。TTL 范围 ±3 EV，M 范围 1/128 至全功率。模拟器首次进入 M 时取 1/128。临时恢复值不跨重启。休眠后首次拨轮仅唤醒。

## 本地运行

```sh
make test
# make test 也会运行 tests/ 下的固件检查器回归测试
make simulator
./simulator
```

每条命令按回车。输入 s 模拟休眠，q 退出。模拟器将补偿写入当前目录的 sim.fec。旧版细分值按最近的 1/3 档恢复。

## 实机移植边界

- 仅在机顶主界面接管指定操作。锁定时优先传入 LOCKED，拨轮事件返回 BLOCKED，必须丢弃，不唤醒、不转发、不积压。长按 MODE 交由原厂锁键逻辑处理。模拟器用 l 模拟锁定和解锁。
- SYNC 和 Zm 键透传。进入变焦等原厂编辑页时，适配器须切换到 MENU 并取消待判定的 SET 手势，拨轮交还原系统。无线及忙碌状态不接管。TTL 显示 EV，M 仅显示功率和微调值。
- set_gesture 在机顶 TTL 下将间隔 35 至 299 ms 的两次短按识别为双击，单击最多等待 300 ms 加一次轮询间隔。参数仅供离线验证。模拟器 d 通过 input.c 发送间隔 120 ms 的两次短按。dispatch 读取当前状态，只有 PASS_THROUGH 交回原厂。回调拒绝时不提交修改。实机仍需接入按键扫描、事件派发、原厂 MULTI 入口、存储和屏幕驱动。须保留原机电量、回电和过热警告。
- 降低操作复杂度优先。TTL 偏差算法与原厂最低档复测见下文。实际输出仍按原厂范围限制，未加入 1/10 EV 或 TCM。
- 未改动原厂固件、热靴通信、闪光时序或安全保护。

## 参考与许可

参考 [godox-firmware-mods](https://github.com/Shiba-inu666/godox-firmware-mods) 在 V100/V480 上区分机顶和无线操作的思路，以及 [estrobo](https://github.com/loomitz/estrobo) 按设备能力约束功率范围的设计。这里独立实现控制逻辑，未移植其他型号的固件或补丁地址。

MIT 许可适用于本项目原创代码。非神牛或索尼官方项目。

## V1.7 样本核对

已从 1637908704185345.rar 提取 V860IIS_V1.7.fri（224506 字节）。运行 `python3 check_baseline.py V860IIS_V1.7.fri` 可核对样本，也可传入原始 RAR。SHA-256 来自本项目收到的样本，只判断字节是否一致，不代表厂商签名验证或刷写许可。已核实双向调节调用，物理键位映射待确认。

随 V1.7 包附带的 V860IIS_Firmware_Instructions_20181024.pdf 指定 G1。该说明只适用于厂商提供的升级包。本仓库没有从 C 源码构建目标设备镜像的工具链。


## 上游核对

[OpenFlash Studio 的索尼版档案](https://github.com/shengmojiaogexing/godox-firmware-lab/tree/6bc1508/devices/v860iis) 中的长度和完整 SHA-256 与本项目 V1.7 样本一致。外层为二进制 FRI。档案描述内部使用分段 Intel HEX。已从基线在内存中解析 79,800 字节应用，不能把外层偏移当作程序地址。

[驱动说明](https://github.com/shengmojiaogexing/godox-firmware-lab/blob/6bc1508/flasher/drivers/README.md) 将 G1 对应到 ATxmega128A1U。多个卡口共用 03EB:2FED。尚未读取本机芯片身份。没有验证拨轮分发、MODE 短按分支、锁键状态和 SET 处理地址。

在本地参考目录可用以下命令核对档案与原包。脚本只读取文件，不执行上游代码。网页人工核对与本地自动核对分开记录。

```sh
python3 check_baseline.py V860IIS_V1.7.fri --reference ../godox-firmware-lab
```

## AVR 调节分支

[六段原始指令的核对记录](AVR.md) 区分共用功率调节、分组补偿和无线主控，附九处区域的只读比对方法。尚未确认机顶主界面的按键入口。

## 机顶输入适配与复现

使用 Python 3.9+、C99 和 make。在仓库根目录执行：

```sh
make -B test
python3 audit_avr.py /path/to/V860IIS_V1.7.fri /path/to/godox-firmware-lab/keypatch/devices/v860iis.py
make avr-check
```

末条需 avr-gcc、avr-libc 和 avr-size 在 PATH 内。以社区记录的 ATxmega128A1U 为候选，使用 AVR GCC 15.1.0 和 libgcc 生成 adapter.avr.o。它需要原厂事件、显示与存储接口，不能直接安装。见 [原包和分发表核对](AVR.md)。

集成入口为 adapter.h 的 route_input。每次冷启动将 input_state 清零，按原厂记录换算出 live。每次切页、锁定、休眠、离机和定时轮询均重新采样，状态变化无按键时传 POLL。每个设备各用一份状态。时间单位为毫秒。仅将确认的短按传为 TOGGLE，长按交回原厂。由调用方将顺时针换算为正格数。上层仅转发 PASS_THROUGH 一次，提交回调须原子接受或拒绝。保留原厂休眠、告警和写入节流。

默认 STOCK_ONLY。DIAL_ONLY 启用拨轮与锁键，DIAL_MODE 再启用短按切档，WITH_SET 增加双击。阶段由集成时选择，用户界面无新增模式。机顶、无线关闭、主页、原厂就绪均需正面证据。未知状态保持原厂路径。在已确认的机顶单灯场景内，锁键先于菜单和忙碌。设备映射仍待核对。

## Sony V1.7 适配进展

sony_route 将已确认的原生状态快照转换为 route_input 的输入。confirmed 默认应置为 false，只有从设备独立确认字段映射且本次快照完整时才能置真。代码没有连接实体按键、热靴、屏幕或写入外设。回调同步接受一次变更，拒绝时不得产生部分更新。电源与显示仍由原厂处理。详见 [按键和参数证据](AVR.md)。

```sh
python3 verify_avr.py /path/to/V860IIS_V1.7.fri
```

此项需要带 target sim 的 avr-gdb 和 avr-gcc。已验证工具链为 Arduino AVR GCC 15.1.0（Atmel 4.0.0）。脚本在临时目录编译适配测试，并从已核对的本地原包取六段指令做 CPU 测试。模拟用 ELF 只存在于临时目录。不会访问 USB。单元测试、指令模拟和实机验收的证据范围各不相同。

## TTL 偏差与原厂最低档复测

复制 measurements.csv 为 readings.csv，保留表头。每个 series 使用相同机身设置、灯头角度、距离、环境与光线性测量方法，直闪和跳闪分组。reference、sample 和 ambient 用同一线性单位，避免饱和，不能直接填 JPEG 亮度、光圈值或 EV。漏闪填 miss=1，其他行填 0。没有实测时保持空表。

- TTL 用零补偿下的目标读数与实际读数配对。扣除环境光后计算 log2(实测/目标)。同组至少三次、无漏闪且每次舍入至同一 1/3 EV 修正值才列出 candidate_thirds。这是保守的实验筛选规则，需用独立数据复测。
- 手动档只接受原厂最低档 1/128+0 的重复测量，比较同档输出偏差、极差和漏闪。已取消 1/256 扩展。

```sh
python3 tools/measure.py readings.csv
```

ttl_request 接收显示补偿原始码与带符号的 1/3 EV 修正格数，输出限幅后的独立请求码。偏差默认零，保留原显示与保存值。只有明确识别机顶 TTL 的实际请求点后才可接入，避免重复叠加。M 档正常码仍限定为 0 到 42 的偶数。

## 冷启动、按键和保存接口

- 每次冷启动创建清零的 sony_session。仅在冷启动初始化期间调用 sony_start。成功后进入 TTL，保留模式高位和原厂 M 档功率。无效记录回到 0 EV。休眠和半按唤醒沿用当前会话。
- sony_press 接收原厂已经判定的按键动作。同一次按下、长按和释放共用一个递增序号，跨键共用计数器。按下到释放之间切页或锁定时，上层须撤销短按。长按首次交回原厂，重复通知丢弃。sony_event 接收拨轮、休眠、唤醒及轮询，切换上下文时立即用新快照轮询。
- 原厂回调必须同步成批提交或原样拒绝。仅在成功调整 TTL 显示值后安排保存。定期调用 sony_flush，在最后一次调整至少 1000 ms 后且当前值仍一致时请求保存。失败至少间隔 1000 ms 重试。断电前未提交的调整可能丢失。四字节记录仅用于适配接口，尚未指定硬件存储位置。
- sony_correct 只处理已独立校准、已确认机顶 TTL 的独立请求副本。未校准、状态无效、请求已偏离显示值等情况均保持请求原样。尚无实测校准参数。
- AVR 构建禁用编译器自动生成的分支查找表，避免引入需要初始化的数据段。avr-check 同时检查未解析符号。通过检查仅说明目标模块能独立解析符号。

## 实机接入教程

刷写前请先阅读 [V1.7 实机接入傻瓜式教程](docs/V1.7-实机接入傻瓜式教程.md)。当前开发包不能直接刷入。

## V1.7 开发基线

本项目以 Sony V860II-S G1 V1.7 为唯一开发基线。仅在原厂加载并校验补偿后调用 sony_start_v17，保留原厂补偿和 M 档功率，切换至 TTL。快照不符合约束时交还原厂。此路径不启动四字节记录的保存流程。提交回调须沿用原厂刷新及保存调度，实机调用点仍待确认。上文 sony_start 和 sony_flush 的独立记录仅用于离线对照。

verify_avr.py 另测原厂补偿加载、保存判断和倒计时，详见 [AVR 核对记录](AVR.md)。尚未确认其他版本降级兼容性。

## V1.7 快照安全边界

`sony_snapshot_valid` 是所有状态入口共用的数值闸门。它拒绝未知 MODE、奇数或超出范围的功率、非法 TTL 补偿和异常锁定值。`confirmed`、热靴、无线、主页、忙碌和菜单状态仍必须由上层独立确认。任何未确认状态都返回原厂路径，不积累拨轮或按键事件。

## 会话 API 的离线契约

调用方在每次冷启动前应调用 `sony_session_reset`，然后只对完整快照调用 `sony_start_v17`。`sony_route`、`sony_event`、`sony_press` 和 `sony_flush` 对空会话或空快照安全返回，不会调用提交或存储回调。回调拒绝时状态保持不变。该契约已由 `test_sony` 覆盖。
