# Typeceptor 美术资源

游戏直接读取 `Games/Typeceptor/Content/Typeceptor` 下的 UE 资源。打开项目即可使用，无需运行生成脚本。模型以米为单位，机头朝 +X，UE 导入后以厘米计。机型是游戏用的外形近似，按现有武器和尾焰挂点建模。

## 源文件

- `Blend/Typeceptor_CoreAssets.blend` 包含 24 个静态网格。打开时显示机群，环境与特效可从大纲视图取消隐藏。飞机预览材质使用相对路径，移动工程时请一并保留 `RealisticTextures`。
- `profiles.py` 定义各机型翼面站位。修改后需一起生成蒙皮和网格。`relief.py` 是地表与海岸遮罩共用的周期性高度场。
- 每段地形的尺寸为 1320 × 2200 米，包含 288 × 480 个网格单元。侵蚀模拟在飞行方向循环取样，首尾两列高度一致。UV0 供地表照片平铺，UV1 读取 `T_Land_Relief` 和 `T_Land_Canopy_Normal`。遮罩的 RGB 分别对应沟谷遮蔽、林地覆盖和沙岸。独立山体将 `ReliefStrength` 设为 0，避免套用海岸地貌。
- `pines.py` 生成四组针叶林剪影。`fleet.py` 按坡度、高度和林地分布在山坡上布置带透明遮罩的面片。材质 `M_Env_Pines` 根据环境光调节林地亮度，随关卡权重覆雪或在沙漠中隐藏。
- `clouds.py` 调用 C++17 编译器生成积云图集。烘焙时在三维密度场中积分光照和透射率，输出四行 RGBA。运行时 `TypeceptorScenery.cpp` 控制远处云层漂移、近处云团穿行和天气染色，阴天与雷暴时顶层云幕随环境光逐渐降低。UE 的高空体积云继续保留。新增积云和林地适合当前向前飞行的镜头，侧视或自由绕飞会暴露面片的局限。
- `T_Jet_J20_Normal` 对应歼-20 的检修盖、铆钉和通风孔。座椅、头盔和喷口机构属于机身网格，外部座舱盖使用 `M_Jet_J20Glass`。第一人称会隐藏自机外壳及其座舱。两个特写镜头分别见 `player_jet_nozzles.png` 和 `player_jet_canopy.png`。
- `T_Ocean_Shelf` 的 R、G、B 通道分别控制浅滩混色、沿岸泡沫和海面明暗变化。海面 UV 尺度与 `materials.py` 中的采样比例配套。原有林地、岩层、雪原和砂岩照片作为地表材质输入继续使用。
- `Previews` 中机群图由 Blender Cycles 渲染。`runtime_*` 为 Mac 上的 UE 游戏画面。竖屏使用桌面渲染器，不能据此推断手机性能。

## 重新生成

以下命令在仓库根目录运行，会覆盖同名美术资源。环境为 macOS、Blender 5.2、UE 5.9，系统 Python 需安装 NumPy、Pillow，涂装编号使用系统 DIN 字体。

```zsh
tools="$PWD/ArtSource/Typeceptor/Tools"
blender="/Applications/Blender.app/Contents/MacOS/Blender"
python3 "$tools/surfaces.py"
python3 "$tools/effects.py"
python3 "$tools/shelf.py"
python3 "$tools/pines.py"
python3 "$tools/clouds.py"
python3 "$tools/avionics.py"
"$blender" -b --python-exit-code 1 -P "$tools/fleet.py"
"$blender" -b "$PWD/ArtSource/Typeceptor/Blend/Typeceptor_CoreAssets.blend" --python-exit-code 1 -P "$tools/previews.py"
python3 "$tools/lineup.py"
```

在已编译的项目中原位导入。单独更新某一类时，可给导入命令设置环境变量，如 `TC_PREFIX=SM_Player,T_Jet_J20`。同样的前缀可用于 `TC_MESHES=SM_Player`，在保存完整 Blender 文件的同时仅导出指定的 FBX。脚本依赖项目中现有的材质实例和挂点。首次启动 UE 编辑器会异步构建贴图、材质和距离场。若短暂出现灰色占位材质，请等资源编译完毕再检查画面。

```zsh
editor="/Users/Shared/Epic Games/UE_5.9/Engine/Binaries/Mac/UnrealEditor-Cmd"
for step in import_assets materials verify; do
  "$editor" "$PWD/Games/Typeceptor/Typeceptor.uproject" -EnablePlugins=PythonScriptPlugin \
    -run=pythonscript -script="$tools/$step.py" -nullrhi -unattended -nosound -nop4 \
    '-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False' || break
done
```

`verify.py` 重新加载贴图和网格，核对源图尺寸、数据贴图色彩空间、材质引用、机身尺寸、海面材质槽和战机挂点。

`runtime_chase.png` 和 `runtime_portrait.png` 分别展示第三人称和第一人称画面。`runtime_coast_4k.png` 在 3840 × 2160 分辨率下隐藏了 HUD。预览图 `runtime_snow.png`、`runtime_dusk.png`、`runtime_storm.png` 在第 1 关调试时分别切换到第 2、3、5 关的环境，关卡标题仍显示第 1 关。截图所用的调试代码只存在于临时工程。
