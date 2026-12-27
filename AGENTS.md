# AGENTS.md

## Git 分支規則

- 從乾淨的 `master` 分支開始修改程式碼之前，**必須先建立並切換到新的工作分支**（例如 `feature/<name>` 或 `fix/<name>`），不要直接留在 `master` 上修改。
- 開始編輯前先用 `git status` 與 `git branch --show-current` 確認當前分支與工作目錄狀態；若目前在乾淨的 `master`，先執行 `git checkout -b <branch-name>` 再開始修改。
