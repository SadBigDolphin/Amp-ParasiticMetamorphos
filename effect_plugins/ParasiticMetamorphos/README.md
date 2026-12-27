# Amp-Parasitic Metamorphos · v0.1.0

Melancholy Dolphin · Windows x64 · VST3

## 安装与启动

1. 解压 ZIP，将整个 `Amp-Parasitic Metamorphos.vst3` 文件夹复制到 `C:\Program Files\Common Files\VST3\`，保留内部目录结构。
2. 在宿主中重新扫描 VST3，将 **Amp-Parasitic Metamorphos** 加载到吉他 DI 轨的效果器插槽。支持单声道或立体声。
3. 从 **01 Parasitic Metamorphosis** 开始，先调 Input 让每次闷音都能清楚起奏，再用 Output 匹配响度。输出没有硬限幅，增加 Depth 或 Master 后请检查峰值。

## 演奏与调音

点击左侧通道按钮可保留当前旋钮设置。顶栏预设箭头会一起调整通道和音色参数，星号表示预设已修改。拖动或滚轮调节旋钮，按住 Shift 拖动可微调，双击回到默认值。

| 页面 | 调整建议 |
| --- | --- |
| GATE | 默认关闭。先提高 Threshold 至停弦时安静，再用 Attack、Hold 和 Release 保留轻拨与泛音尾部。检测信号取自过载前，衰减作用在功放后、箱体前。 |
| INOCULATOR | 在 CLASSIC、MODERN、SERRATED 三种推动方式间切换。使用外置过载时可关闭本模块。Dynamic Tight 可在重拨时进一步收紧低频。 |
| AMP | Tight 控制进入失真前的低频，Depth 增加功放共振，Damping 缩短余振。Master 改变功放推动量。可切换 DIODE 或 TUBE 整流及 50、100、150 W 档位。 |
| CABINET | 选择四款算法箱体之一，搭配 D57、D421、R121 或 D906。Position 从中心移向边缘，Distance 调整距离，Blend 是麦克风 B 的比例。 |
| EQ | 箱体后提供每倍频程 12 dB 的低切和高切。使用外部箱体时可单独关闭。 |

## 载入用户 IR

在 CABINET 页点击 **LOAD IR**，选择单声道或立体声 WAV、AIFF 或 FLAC 文件。支持 8–192 kHz，长度上限 2 秒。载入后会自动重采样并归一化，保留前置静音。USER IR 会替换内置箱体及双麦，工程中保存解码后的采样，重新打开时无需原文件。没有可用 IR 时回退到内置箱体。外接箱体时可选择 BYPASS。

## 设置

- 过采样提供 Off、4× 和 8×。新实例默认 Off，在宿主采样率下处理。自动化时用 **Oversampling Enabled** 开关，用 **Oversampling** 选择倍率。旧工程沿用已保存的倍率。
- 三个档位和全局旁通均报告 6 个采样的延迟。插件报告的尾音长度为 2.5 秒。
- 显示模式提供 Full、Eco 和 Static，默认 Eco。Gain、Flesh、Viscosity、Guts 和 Teeth 决定五个发育阶段。停奏后保留当前形态，显示模式不影响声音。
- 随附的 [parameters.json](parameters.json) 列出了全部 44 个宿主参数的名称、默认值和范围。
