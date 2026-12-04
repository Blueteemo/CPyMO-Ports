# macOS 拖拽安装磁盘映像

在装有 Xcode Command Line Tools 的 macOS 上运行。输入为已构建并签名的 macOS 发布 ZIP 解压后的目录，其中应有 `CPyMO.app`、`Licenses`、`BuildInfo.txt` 与 `使用说明.txt`。

```sh
python3 -m venv /tmp/cpymo-dmg-venv
source /tmp/cpymo-dmg-venv/bin/activate
python3 -m pip install 'dmgbuild==1.6.5'
bash build-dmg.sh /path/to/unpacked-release ./CPyMO-1.0.0-macOS-Apple-Silicon.dmg
```

脚本只制作外层 DMG，不重签或修改原应用。安装背景与卷图标由包内原始 CPyMO 字标及应用图标生成。发布前应挂载检查卷图标和「应用程序」链接，并用脚本输出的 SHA-256 校验公开下载的文件。
