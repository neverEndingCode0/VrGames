# 《童年乐园》1.0.0 评审安装包

此分支提供和 GitHub Release 完全一致的 ARM64 Shipping APK。PICO 评审方可以使用已配置的只读 Deploy Key，通过 SSH 浅克隆此分支。

```sh
git clone --depth 1 --single-branch --branch pico-review-1.0.0 git@github.com:neverEndingCode0/VrGames.git
cd VrGames/PICOReview
cat ChildlikeFun-1.0.0-pico-arm64.apk.part-* > ChildlikeFun-1.0.0-pico-arm64.apk
shasum -a 256 -c SHA256SUMS
```

校验通过后可用 PICO CLI 将安装包部署到 PICO OS 6 模拟器。游戏内无需账号。试玩步骤见根目录 README 及 [GitHub Release](https://github.com/neverEndingCode0/VrGames/releases/tag/pico-v1.0.0)。

对应源码提交为 `5497d2f66d8ade1117e59db042a3ef8b9e95097d`。[本次构建的玩法说明](https://github.com/neverEndingCode0/VrGames/blob/5497d2f66d8ade1117e59db042a3ef8b9e95097d/README.md)
