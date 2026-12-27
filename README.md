# Amp-Parasitic Metamorphos

**Melancholy Dolphin** · Windows x64 · VST3 · v0.1.0

A high-gain guitar amp for modern brutal death metal. Three channels, dual-mic cabinet modeling and custom impulse responses let you shape the attack and weight of down-tuned riffs. A biomechanical parasite evolves with your settings and reacts to each pick stroke.

**[下载 Windows x64 VST3（ZIP）](https://github.com/SadBigDolphin/Amp-ParasiticMetamorphos/releases/download/v0.1.0/ParasiticMetamorphos-0.1.0-Windows-x64.zip)** · [发行说明](https://github.com/SadBigDolphin/Amp-ParasiticMetamorphos/releases/tag/v0.1.0) · [安装与调音指南](effect_plugins/ParasiticMetamorphos/README.md) · [44 个宿主参数](effect_plugins/ParasiticMetamorphos/parameters.json)

![Amp-Parasitic Metamorphos 默认主面板](docs/Amp.png)

## 三个通道

| 通道 | 适合的演奏 | 调音起点 |
| --- | --- | --- |
| PARASITE | 低弦连续闷音、切分重音 | 先用 Tight 收紧起音，再用 Depth 补回撞击感。 |
| ANOMALY | 慢速 Slam、半音滑动 | 提高 Flesh 和 Viscosity，让低中频更厚，连续音之间保留一些黏连。 |
| EXCISION | 高速轮拨、跨弦和复杂节奏 | 增加 Damping 缩短低频拖尾，用 Teeth 突出拨片。 |

左侧通道按钮保留旋钮位置，顶栏可切换三套完整预设。五个发育阶段由音色设置决定，拨弦会带动口器、节肢和卵囊。通过齿轮菜单可切换静态显示。

| ANOMALY · 孵化 | EXCISION · 完全变态 |
| --- | --- |
| ![ANOMALY](docs/Anomaly.png) | ![EXCISION](docs/Excision.png) |

## 信号链与箱体

吉他 DI → 输入微调 → Inoculator → Tight → 多级前级 → 三段音调 → 功放与共振 → 门控衰减 → 箱体 → 后置 EQ → 输出微调

四款内置 4×12 箱体支持双麦克风混合。两支麦克风可分别选型号、位置和距离。载入用户 IR 后，响应会随工程保存。也可以旁通箱体，接入自己的箱体插件。

![双麦克风箱体面板](docs/Cabinet.png)

## 从源码构建

需要 CMake、支持 C++20 的编译器和 [JUCE](https://github.com/juce-framework/JUCE) 源码。以下命令使用 Visual Studio 2026 x64，已测试的 JUCE 版本为 9.0.7。将 JUCE 放在仓库根目录的 `JUCE/` 下，或在配置时添加 `-DJUCE_SOURCE_DIR="D:/path/to/JUCE"`。

```powershell
./Enter-DevShell.ps1
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release --target ParasiticMetamorphos_VST3 ParasiticChecks ParasiticHost --parallel 1 -- /nr:false
```

### 运行测试

```powershell
$build = 'build/effect_plugins/ParasiticMetamorphos'
$params = 'effect_plugins/ParasiticMetamorphos/parameters.json'
$bundle = "$build/ParasiticMetamorphos_artefacts/Release/VST3/Amp-Parasitic Metamorphos.vst3"
& "$build/Release/ParasiticChecks.exe" $params "$build/Checks"
& "$build/Release/ParasiticHost.exe" $bundle $params
```

处理器测试覆盖参数清单、工程恢复、用户 IR、双实例隔离、门控和旁通。测试矩阵涵盖 44.1、48、96 kHz 以及 64、256、1024 采样块。独立 JUCE 宿主会实际加载 VST3 并检查参数与音频输出。此版本尚未在 FL Studio 中验证工程重载。
