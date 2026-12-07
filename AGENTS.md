# NetSwitch 项目协作规范

## 功能迭代完成条件

每次功能迭代都必须在同一轮工作中同步更新 [README.md](README.md) 和 [HANDOFF.md](HANDOFF.md)。两份文档均已更新并核对后，才能将本次迭代标记为完成。

- **README.md** 面向使用者，说明本次涉及的功能、操作入口、使用步骤、配置项、默认行为和限制。
- **HANDOFF.md** 面向后续接手者，记录本次变更、关键决策、实现进度、部署状态、验证结果和待办事项。

交付前，对照实际实现和测试结果核对两份文档，确保功能名称、版本、默认值和行为描述一致。明确区分已实现、已部署和已验证的内容。

## 本机信息与公开内容

- 开始工作时，若本机有 `.local/CONTEXT.md`，先读取其中与任务相关的环境说明。只把它作为本机参考。文件不存在时使用仓库示例，不能据此推断实际部署状态。
- 本机账户、绝对路径、内网域名、SSID、网关、共享盘、部署记录等只保存在本机。构建映射沿用 `.local/profile.json`，其他项目备注更新到 `.local/CONTEXT.md`。不要将这些值复制进已跟踪文件、提交说明、PR、Issue 或发布说明。密码、令牌和私钥不得写入这两个文件。
- 公开文档、源码和测试使用示例值。可以保留经确认可公开的公网域名。分享截图前逐张检查画面和元数据，涉及本机环境的页面用示例配置重新截图。仅在人工复核后更新 `scripts/check-public.py` 中对应路径的 SHA-256。

## 提交和上传前检查

1. 核对 `git status --short --branch`，用 `git add -- <文件路径>` 逐项暂存本次改动。用 `git check-ignore -v .local/CONTEXT.md .local/profile.json` 确认忽略规则，用 `git ls-files -- .local/` 确认没有已跟踪的本机文件。不得强制添加被忽略的配置和构建产物。
2. 运行 `git diff --cached --check` 和 `make check-public`，再人工审查 `git diff --cached --name-status`、`git diff --cached` 及图片。扫描覆盖整个 Git 索引，无法替代对提交历史、截图和发布附件的检查。发现风险先停止上传，修正后重新暂存并复查。
3. 提交前在本机核对 `git var GIT_AUTHOR_IDENT` 和 `git var GIT_COMMITTER_IDENT`。两者都应使用公开昵称和 GitHub 的 `@users.noreply.github.com` 邮箱。不要在日志或回复里粘贴私人身份信息。
4. 若需上传 Release 附件，从不含本机配置的干净源码副本构建，单独检查解压后的内容、嵌入配置和元数据。不要直接打包工作目录、本机应用、诊断记录或 `.git/`。

## GitHub 推送

- 本项目使用本地 Git 提交，`origin` 通过 HTTPS 拉取、SSH 推送。写入使用仅授权给本仓库的长期部署密钥，由仓库级 `core.sshCommand` 选择。保留现有密钥和主机验证设置，不改全局配置，不用可能暴露私人邮箱的网页或连接器代提交。
- 用户要求推送更新时，核对 `git remote get-url --push origin` 指向目标仓库，运行 `git fetch origin`。以 `main` 为例，检查 `git log --format=fuller -p origin/main..HEAD` 中每条待推送提交的身份、说明、文件和差异，包括后来已删除的内容。确认分支正确、远端可快进、检查通过后，直接执行 `git push origin main`。不强推，不覆盖远端新提交。
- 推送后用 `git ls-remote origin refs/heads/main` 与 `git rev-parse HEAD` 核对提交号，并检查 `git status -sb`。涉及 README 图片或下载链接时，在 GitHub 页面验证可用性。
- 如已公开敏感内容，先停止继续传播，撤销或轮换已泄露的凭据。将本机值移到忽略目录，公开部分改用示例。删除当前文件不能清除旧提交，先评估受影响的分支、标签和附件，再单独确认历史清理方案。报告风险时仅说明类型和位置。
