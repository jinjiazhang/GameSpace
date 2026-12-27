# Typeceptor 美术资源

游戏直接读取 `Games/Typeceptor/Content/Typeceptor` 下的 UE 资源。打开项目即可使用，无需运行生成脚本。模型以米为单位，机头朝 +X，UE 导入后以厘米计。机型是游戏用的外形近似，按现有武器和尾焰挂点建模。

## 源文件

- `Blend/Typeceptor_CoreAssets.blend` 包含 24 个静态网格。打开时显示机群，环境与特效可从大纲视图取消隐藏。飞机预览材质使用相对路径，移动工程时请一并保留 `RealisticTextures`。
- `profiles.py` 定义各机型翼面站位。修改后需一起生成蒙皮和网格。`relief.py` 是地表与海岸遮罩共用的周期性高度场。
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
python3 "$tools/avionics.py"
"$blender" -b --python-exit-code 1 -P "$tools/fleet.py"
"$blender" -b "$PWD/ArtSource/Typeceptor/Blend/Typeceptor_CoreAssets.blend" --python-exit-code 1 -P "$tools/previews.py"
python3 "$tools/lineup.py"
```

在已编译的项目中原位导入。单独更新某一类时，可给导入命令设置环境变量，如 `TC_PREFIX=SM_Player,T_Jet_J20`。脚本依赖项目中现有的材质实例和挂点。编辑器下次加载时编译变更过的材质。

```zsh
editor="/Users/Shared/Epic Games/UE_5.9/Engine/Binaries/Mac/UnrealEditor-Cmd"
for step in import_assets materials verify; do
  "$editor" "$PWD/Games/Typeceptor/Typeceptor.uproject" -EnablePlugins=PythonScriptPlugin \
    -run=pythonscript -script="$tools/$step.py" -nullrhi -unattended -nosound -nop4 \
    '-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False' || break
done
```

`verify.py` 重新加载贴图和网格，核对源图尺寸、数据贴图色彩空间、材质引用、机身尺寸、海面材质槽和战机挂点。

预览图 `runtime_dusk.png` 是第 1 关调试时切换到第 3 关沙漠光照与地表的结果。关卡标题仍显示第 1 关。截图所用的临时调试逻辑未写入正式游戏。
