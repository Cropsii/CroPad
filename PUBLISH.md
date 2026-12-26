# Как залить проект из VS Code

1. Распакуй архив и открой папку CroPad в VS Code. В ней должны находиться README.md, .github/workflows/build.yml, src и Makefile.
2. Открой Source Control (Ctrl+Shift+G / Cmd+Shift+G). Нажми Initialize Repository и сделай первый commit со всеми файлами.
3. Убедись, что текущая ветка называется main. Если VS Code создал master, выполни в встроенном терминале `git branch -M main`. Нажми Publish Branch / Publish to GitHub и выбери публичный репозиторий CroPad аккаунта Cropsii.
4. После push зайди на GitHub в Actions. Workflow Build CroPad сам скачает VitaSDK, соберёт VPK, проверит его и запустит тесты.
5. После успешной сборки новой версии в Releases появится релиз с отметкой Latest. В нём будут CroPad.vpk и SHA256SUMS.

Если репозиторий уже существует, подключи его как remote из VS Code и отправь main. Если Actions выключены, включи их в Settings > Actions > General. Workflow использует встроенный токен GitHub с разрешением contents: write только на шаге публикации релиза.

Никаких локальных сборок или ручной загрузки релиза не требуется. Каждый push в main создаёт новый артефакт в Actions. Если нужен новый релиз, измени номер версии в src/version.h, сделай commit и push. Описание можно добавить в docs/releases/vX.Y.Z.md до отправки. Если файла нет, GitHub сгенерирует текст автоматически. Minor и patch должны быть от 0 до 9, чтобы номер помещался в поле APP_VER Vita.

В VS Code есть дополнительная задача сборки через Ctrl+Shift+B (Cmd+Shift+B на Mac), если VitaSDK уже установлен локально. Для обычной публикации она не нужна.

Не выкладывай build/, VPK вручную, личные логи и CroPad.host. Эти файлы исключены через .gitignore.
