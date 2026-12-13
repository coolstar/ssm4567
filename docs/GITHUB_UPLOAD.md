# 上传 GitHub / 保留 Fork 关系

本ZIP是纯源码工作树，不包含Git历史或`.git`目录。ZIP本身不能创建GitHub的Fork关联。

## 方法A：真正Fork（推荐）

1. 打开 <https://github.com/coolstar/ssm4567>，点Fork，创建到你的账户。
2. 用Git克隆你的fork，然后把本ZIP解压出的目录**里面的文件**覆盖到仓库根。保留README、许可证、docs、scripts、tools、.github等，不把它们再套一层目录。
3. 确认diff只含本次修改和文档，不含秘密/驱动备份，再commit/push。

```bash
git clone https://github.com/YOUR_USERNAME/ssm4567.git
cd ssm4567
# 在这里覆盖ZIP解压目录内文件（不要覆盖.git）
git status --short
git diff --stat
git add .
git commit -m "Add Chell SSM4567 fixes and bounded diagnostics"
git push
```

不要把其他本地开发目录（UU scripts、.uu-target.json、target-feedback、test keys、旧AVS包）复制进仓库。

## 方法B：新建仓库

在GitHub新建空仓库，随后把解压目录作为工作树：

```bash
git init
git add .
git commit -m "Import community-modified Chell SSM4567 1.0.2.7 source"
git branch -M main
git remote add origin https://github.com/YOUR_USERNAME/ssm4567-chell.git
git push -u origin main
```

网页上传时打开“Add file → Upload files”，上传解压后的所有源码文件，不是只上传ZIP；确保系统显示隐藏文件，否则`.github/workflows`、`.gitignore`、`.gitattributes`可能漏掉。大量目录/隐藏文件用Git上传更可靠。

## 提交前

- 阅读README及docs/TESTING.md，不把这个snapshot描述为正式稳定/微软签名版本。
- ZIP中没有SYS/CAT/证书/PFX/私钥，其他人的自编译包必须自行合法签名。
- 顶层SHA256SUMS.txt用于核对本次公开snapshot，修改文件后应重新生成或移除，不能把旧清单当新内容的证明。
- `.github/workflows/host-tests.yml`只跑parser mock，不进行驱动部署、签名或原机测试。
- 保留LICENSE.txt、NOTICE.md、UPSTREAM.md及licenses/Apache-2.0.txt。
