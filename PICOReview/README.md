# PICO 送评 APK

此分支随附《童年乐园》0.8.0 ARM64 安装包。评审使用 VibeLab 配置的 GitHub 只读部署凭据克隆后，可从 Git 对象取出安装包。

```bash
git clone --depth 1 --branch pico-review-0.8.0 git@github.com:neverEndingCode0/VrGames.git
cd VrGames/PICOReview
cat ChildlikeFun-0.8.0.apk.part-aa ChildlikeFun-0.8.0.apk.part-ab > ChildlikeFun-0.8.0-pico-arm64.apk
shasum -a 256 -c SHA256SUMS
```

拥有该仓库网页访问权限时，也可以从 [GitHub Release](https://github.com/neverEndingCode0/VrGames/releases/tag/pico-v0.8.0) 下载同一 APK。工程构建和试玩步骤见 [项目说明](../README.md)。

APK 对应的源码 Commit ID 为 `9c441d44ce52ebbbdaeaa62c8fd0fbd3d910c174`。
