# Godox V860II-S Enhanced · 极简版

面向 Sony α7C II 热靴单灯拍摄。只提供一套操作，不设 Lite/Pro 切换或新增高级菜单。

**当前交付为电脑上的 C99 模拟器。未接入 V1.7 原机，不能刷写。**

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
- 降低操作复杂度优先。TTL 校准、1/256、细分步长和 TCM 的历史实验不进入当前运行代码。没有实测出光数据，不宣称硬件支持。
- 未改动原厂固件、热靴通信、闪光时序或安全保护。

## 参考与许可

参考 [godox-firmware-mods](https://github.com/Shiba-inu666/godox-firmware-mods) 在 V100/V480 上区分机顶和无线操作的思路，以及 [estrobo](https://github.com/loomitz/estrobo) 按设备能力约束功率范围的设计。这里独立实现控制逻辑，未移植其他型号的固件或补丁地址。

MIT 许可适用于本项目原创代码。非神牛或索尼官方项目。

## V1.7 样本核对

已从 1637908704185345.rar 提取 V860IIS_V1.7.fri（224506 字节）。运行 `python3 check_baseline.py V860IIS_V1.7.fri` 可核对样本，也可传入原始 RAR。SHA-256 来自本项目收到的样本，只判断字节是否一致，不代表厂商签名验证或刷写许可。尚未定位固件内的按键处理函数。

随 V1.7 包附带的 V860IIS_Firmware_Instructions_20181024.pdf 指定 G1。该说明只适用于厂商提供的升级包。本仓库没有从 C 源码构建目标设备镜像的工具链。


## 上游核对

[OpenFlash Studio 的索尼版档案](https://github.com/shengmojiaogexing/godox-firmware-lab/tree/6bc1508/devices/v860iis) 中的长度和完整 SHA-256 与本项目 V1.7 样本一致。外层为二进制 FRI。档案描述内部使用分段 Intel HEX。本项目未提取内部镜像，不能把外层偏移当作程序地址。

[驱动说明](https://github.com/shengmojiaogexing/godox-firmware-lab/blob/6bc1508/flasher/drivers/README.md) 将 G1 对应到 ATxmega128A1U。多个卡口共用 03EB:2FED。尚未读取本机芯片身份。没有验证拨轮分发、MODE 短按分支、锁键状态和 SET 处理地址。

在本地参考目录可用以下命令核对档案与原包。脚本只读取文件，不执行上游代码。网页人工核对与本地自动核对分开记录。

```sh
python3 check_baseline.py V860IIS_V1.7.fri --reference ../godox-firmware-lab
```

## AVR 调节分支

[六段原始指令的核对记录](AVR.md) 区分共用功率调节、分组补偿和无线主控，附九处区域的只读比对方法。尚未确认机顶主界面的按键入口。
