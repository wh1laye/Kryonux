#ifndef KRYNTAL_MESSAGES_H
#define KRYNTAL_MESSAGES_H

#define MESSAGES(X) \
	X(M_WELCOME, \
	  "Kryntal {} - type 'help' for commands, 'exit' to quit.", \
	  "Kryntal {} - введите 'help' для списка команд, 'exit' для выхода.") \
	X(M_HELP_HEAD, "Built-in commands:", "Встроенные команды:") \
	X(M_HELP_HELP, "  help                show this help", \
	  "  help                показать эту справку") \
	X(M_HELP_EXIT, "  exit [CODE]         leave the shell", \
	  "  exit [CODE]         выйти из оболочки") \
	X(M_HELP_CD, "  cd [DIR]            change the working directory", \
	  "  cd [DIR]            сменить рабочий каталог") \
	X(M_HELP_PWD, "  pwd                 print the working directory", \
	  "  pwd                 показать рабочий каталог") \
	X(M_HELP_EXPORT, "  export [NAME[=V]]   export variables or list them", \
	  "  export [ИМЯ[=З]]    экспортировать переменные или показать их") \
	X(M_HELP_UNSET, "  unset NAME...       remove variables", \
	  "  unset ИМЯ...        удалить переменные") \
	X(M_HELP_ENV, "  env                 print the environment", \
	  "  env                 показать окружение") \
	X(M_HELP_ALIAS, "  alias [NAME[=V]]    define aliases or list them", \
	  "  alias [ИМЯ[=З]]     задать алиасы или показать их") \
	X(M_HELP_UNALIAS, "  unalias [-a] NAME   remove aliases", \
	  "  unalias [-a] ИМЯ    удалить алиасы") \
	X(M_HELP_RETURN, "  return [CODE]       leave a function", \
	  "  return [CODE]       выйти из функции") \
	X(M_HELP_LOCAL, "  local NAME[=V]      declare a function variable", \
	  "  local ИМЯ[=З]       объявить переменную функции") \
	X(M_HELP_COLON, "  :                   do nothing", \
	  "  :                   ничего не делать") \
	X(M_HELP_ECHO, "  echo [-n] [ARGS]    print the arguments", \
	  "  echo [-n] [ARGS]    вывести аргументы") \
	X(M_HELP_LANG, "  lang [en|ru]        show or switch the interface language", \
	  "  lang [en|ru]        показать или сменить язык интерфейса") \
	X(M_HELP_CONFIG, "  config              show the active configuration", \
	  "  config              показать действующую конфигурацию") \
	X(M_HELP_HISTORY, "  history [N|clear]   show or clear the command history", \
	  "  history [N|clear]   показать или очистить историю команд") \
	X(M_HELP_PROMPT, "  prompt [-c]         preview the prompt (-c with colours)", \
	  "  prompt [-c]         показать приглашение (-c с цветами)") \
	X(M_HELP_THEME, "  theme [NAME]        list the colour themes or switch the theme", \
	  "  theme [ИМЯ]         показать цветовые темы или сменить тему") \
	X(M_HELP_VERSION, "  version             print the version", \
	  "  version             показать версию") \
	X(M_HELP_TAIL, "Any other command is started as an external program.", \
	  "Любая другая команда запускается как внешняя программа.") \
	X(M_HELP_SYNTAX, \
	  "Syntax: 'text' \"text\" \\c $VAR ${VAR} $? | && || ; < > >> 2> 2>&1", \
	  "Синтаксис: 'текст' \"текст\" \\c $VAR ${VAR} $? | && || ; < > >> 2> 2>&1") \
	X(M_HELP_EDIT, \
	  "Editing: Tab complete, Right/Ctrl+F accept suggestion, Ctrl+R search history, Up/Down browse, Ctrl+A/E/B/F/K/U/W/Y/L, Ctrl+D", \
	  "Редактирование: Tab дополнение, Вправо/Ctrl+F принять подсказку, Ctrl+R поиск по истории, Вверх/Вниз обзор, Ctrl+A/E/B/F/K/U/W/Y/L, Ctrl+D") \
	X(M_HELP_FUNC, \
	  "Functions: name() { cmd; ... } or fn name { cmd; ... }; $1..$9 $# $@ $* in bodies", \
	  "Функции: name() { cmd; ... } или fn name { cmd; ... }; $1..$9 $# $@ $* в теле") \
	X(M_ERR_PROMPT_USAGE, "kryntal: prompt: usage: prompt [-c]", \
	  "kryntal: prompt: использование: prompt [-c]") \
	X(M_ERR_THEME_USAGE, "kryntal: theme: usage: theme [NAME]", \
	  "kryntal: theme: использование: theme [ИМЯ]") \
	X(M_ERR_THEME_UNKNOWN, "kryntal: theme: unknown theme: {}", \
	  "kryntal: theme: неизвестная тема: {}") \
	X(M_ERR_HISTORY_USAGE, "kryntal: history: usage: history [N | clear]", \
	  "kryntal: history: использование: history [N | clear]") \
	X(M_ERR_HISTORY_IO, "kryntal: history: {}", "kryntal: history: {}") \
	X(M_ERR_ALIAS_NAME, "kryntal: alias: '{}': invalid alias name", \
	  "kryntal: alias: '{}': недопустимое имя алиаса") \
	X(M_ERR_ALIAS_NF, "kryntal: alias: {}: not found", \
	  "kryntal: alias: {}: не найден") \
	X(M_ERR_UNALIAS_NF, "kryntal: unalias: {}: not found", \
	  "kryntal: unalias: {}: не найден") \
	X(M_ERR_UNALIAS_USAGE, "kryntal: unalias: usage: unalias [-a] NAME...", \
	  "kryntal: unalias: использование: unalias [-a] ИМЯ...") \
	X(M_ERR_RETURN, "kryntal: return: can only return from a function", \
	  "kryntal: return: допустимо только внутри функции") \
	X(M_ERR_RETURN_NUM, "kryntal: return: {}: numeric argument required", \
	  "kryntal: return: {}: требуется числовой аргумент") \
	X(M_ERR_LOCAL, "kryntal: local: can only be used in a function", \
	  "kryntal: local: допустимо только внутри функции") \
	X(M_ERR_FUNC_DEPTH, "kryntal: {}: maximum function nesting depth exceeded", \
	  "kryntal: {}: превышена максимальная вложенность функций") \
	X(M_ERR_NOT_BUILTIN, "kryntal: builtin: {}: not a shell builtin", \
	  "kryntal: builtin: {}: не встроенная команда") \
	X(M_ERR_SCRIPT, "kryntal: {}", "kryntal: {}") \
	X(M_ERR_INTERP, "kryntal: bad interpreter: {}", \
	  "kryntal: неверный интерпретатор: {}") \
	X(M_ERR_BINARY, "kryntal: {}: cannot execute binary file", \
	  "kryntal: {}: не удаётся выполнить двоичный файл") \
	X(M_ERR_ARGS, "kryntal: {}: too many arguments", \
	  "kryntal: {}: слишком много аргументов") \
	X(M_ERR_TOKEN, "kryntal: syntax error near unexpected token '{}'", \
	  "kryntal: синтаксическая ошибка рядом с '{}'") \
	X(M_ERR_EOL, "kryntal: syntax error: unexpected end of line", \
	  "kryntal: синтаксическая ошибка: неожиданный конец строки") \
	X(M_ERR_SUBST, "kryntal: {}: bad substitution", \
	  "kryntal: {}: неверная подстановка") \
	X(M_ERR_AMBIG, "kryntal: {}: ambiguous redirect", \
	  "kryntal: {}: неоднозначное перенаправление") \
	X(M_ERR_BADFD, "kryntal: {}: bad file descriptor", \
	  "kryntal: {}: неверный файловый дескриптор") \
	X(M_ERR_REDIR, "kryntal: {}", "kryntal: {}") \
	X(M_ERR_PIPE, "kryntal: cannot create a pipe: {}", \
	  "kryntal: не удаётся создать канал: {}") \
	X(M_ERR_IDENT, "kryntal: {}: not a valid identifier", \
	  "kryntal: {}: недопустимый идентификатор") \
	X(M_ERR_BADOPT, "kryntal: {}: invalid option", \
	  "kryntal: {}: недопустимый параметр") \
	X(M_ERR_NOT_FOUND, "kryntal: {}: command not found", \
	  "kryntal: {}: команда не найдена") \
	X(M_ERR_EXEC, "kryntal: {}: cannot execute", \
	  "kryntal: {}: не удаётся выполнить") \
	X(M_ERR_FORK, "kryntal: cannot create a process: {}", \
	  "kryntal: не удаётся создать процесс: {}") \
	X(M_ERR_CD, "kryntal: cd: {}", "kryntal: cd: {}") \
	X(M_ERR_CD_NOHOME, "kryntal: cd: HOME is not set", \
	  "kryntal: cd: переменная HOME не задана") \
	X(M_ERR_CD_NOOLD, "kryntal: cd: OLDPWD is not set", \
	  "kryntal: cd: переменная OLDPWD не задана") \
	X(M_ERR_PWD, "kryntal: pwd: {}", "kryntal: pwd: {}") \
	X(M_ERR_EXIT_NUM, "kryntal: exit: {}: numeric argument required", \
	  "kryntal: exit: {}: требуется числовой аргумент") \
	X(M_ERR_EXIT_ARGS, "kryntal: exit: too many arguments", \
	  "kryntal: exit: слишком много аргументов") \
	X(M_ERR_QUOTE, "kryntal: syntax error: unterminated quote", \
	  "kryntal: синтаксическая ошибка: незакрытая кавычка") \
	X(M_ERR_TOO_MANY, "kryntal: syntax error: too many words", \
	  "kryntal: синтаксическая ошибка: слишком много слов") \
	X(M_ERR_LANG_UNKNOWN, "kryntal: unknown language '{}' (available: en, ru)", \
	  "kryntal: неизвестный язык '{}' (доступно: en, ru)") \
	X(M_ERR_OPT, "kryntal: unknown option: {}", \
	  "kryntal: неизвестный параметр: {}") \
	X(M_ERR_OPT_ARG, "kryntal: option requires an argument: {}", \
	  "kryntal: параметру требуется аргумент: {}") \
	X(M_ERR_NOMEM, "kryntal: out of memory", "kryntal: недостаточно памяти") \
	X(M_LANG_CURRENT, "Language: {}", "Язык: {}") \
	X(M_LANG_SET, "Language switched to {} for this session.", \
	  "Язык переключён на {} для текущего сеанса.") \
	X(M_THEME_HEAD, "Themes (* marks the active one):", \
	  "Темы (* отмечает активную):") \
	X(M_THEME_SRC_BUILTIN, "built-in", "встроенная") \
	X(M_THEME_SRC_SYSTEM, "system", "системная") \
	X(M_THEME_SRC_USER, "user", "пользовательская") \
	X(M_THEME_SET, "Theme switched to {} for this session.", \
	  "Тема переключена на {} для текущего сеанса.") \
	X(M_CFG_PATH, "Config file: {}", "Файл конфигурации: {}") \
	X(M_CFG_MISSING, "Config file not found, defaults are used.", \
	  "Файл конфигурации не найден, используются значения по умолчанию.") \
	X(M_CFG_LANG, "lang = {}", "lang = {}") \
	X(M_CFG_SRC, "Language source: {}", "Источник языка: {}") \
	X(M_CFG_PROMPT, "prompt = {}", "prompt = {}") \
	X(M_CFG_HIGHLIGHT, "highlight = {}", "highlight = {}") \
	X(M_CFG_SUGGEST, "suggest = {}", "suggest = {}") \
	X(M_COMP_QUERY, "Display all {} possibilities? (y or n)", \
	  "Показать все варианты ({})? (y или n)") \
	X(M_CFG_LINE, "{}", "{}") \
	X(M_CFG_ALIASES, "aliases = {}", "aliases = {}") \
	X(M_CFG_FUNCS, "functions = {}", "functions = {}") \
	X(M_CFG_HISTORY, "History file: {}", "Файл истории: {}") \
	X(M_HISTORY_EMPTY, "History is empty.", "История пуста.") \
	X(M_SEARCH_REV, "(reverse-i-search)", "(поиск-назад)") \
	X(M_SEARCH_REV_FAIL, "(failed reverse-i-search)", "(не найдено, поиск-назад)") \
	X(M_SEARCH_FWD, "(i-search)", "(поиск-вперёд)") \
	X(M_SEARCH_FWD_FAIL, "(failed i-search)", "(не найдено, поиск-вперёд)") \
	X(M_SRC_DEFAULT, "default", "по умолчанию") \
	X(M_SRC_CONFIG, "config file", "файл конфигурации") \
	X(M_SRC_ENV, "KRYNTAL_LANG", "KRYNTAL_LANG") \
	X(M_SRC_CLI, "--lang", "--lang") \
	X(M_SRC_SESSION, "lang command", "команда lang") \
	X(M_WARN_CFG_READ, "kryntal: {}: cannot read the config file", \
	  "kryntal: {}: не удаётся прочитать файл конфигурации") \
	X(M_WARN_CFG_SYNTAX, "kryntal: {}: invalid line, ignored", \
	  "kryntal: {}: некорректная строка, пропущена") \
	X(M_WARN_CFG_KEY, "kryntal: {}: unknown key, ignored", \
	  "kryntal: {}: неизвестный ключ, пропущен") \
	X(M_WARN_CFG_VALUE, "kryntal: {}: invalid value, ignored", \
	  "kryntal: {}: некорректное значение, пропущено") \
	X(M_WARN_THEME_MISSING, "kryntal: {}: theme not found, ignored", \
	  "kryntal: {}: тема не найдена, пропущена") \
	X(M_WARN_THEME_READ, "kryntal: {}: cannot read the theme file, ignored", \
	  "kryntal: {}: не удаётся прочитать файл темы, пропущена") \
	X(M_WARN_HIST_WRITE, "kryntal: {}: cannot write the history file", \
	  "kryntal: {}: не удаётся записать файл истории") \
	X(M_WARN_ENV_LANG, "kryntal: KRYNTAL_LANG: unsupported value '{}', ignored", \
	  "kryntal: KRYNTAL_LANG: неподдерживаемое значение '{}', пропущено") \
	X(M_USAGE, \
	  "Usage: kryntal [OPTIONS] [SCRIPT [ARGS...]]\n" \
	  "       kryntal -c COMMAND [NAME [ARGS...]]\n\n" \
	  "Options:\n" \
	  "  -c COMMAND      run COMMAND and exit\n" \
	  "  --lang LANG     interface language: en or ru\n" \
	  "  -V, --version   print the version and exit\n" \
	  "  -h, --help      show this help and exit\n\n" \
	  "A SCRIPT whose first line is #!/bin/sh, #!/bin/bash or any other\n" \
	  "interpreter is handed to that interpreter; a #!/usr/bin/env kryntal\n" \
	  "script or a file without a shebang is run by Kryntal itself, except\n" \
	  "*.sh and *.bash files, which go to /bin/sh and bash.\n\n" \
	  "Environment:\n" \
	  "  KRYNTAL_LANG    interface language: en or ru\n" \
	  "  KRYNTAL_CONFIG  path of the config file\n" \
	  "  KRYNTAL_HISTORY path of the history file\n" \
	  "  KRYNTAL_THEMES  directory with the theme files\n\n" \
	  "Default config file: ~/.config/kryntal/config\n" \
	  "Default history file: ~/.config/kryntal/history\n" \
	  "Default themes directory: ~/.config/kryntal/themes", \
	  "Использование: kryntal [ПАРАМЕТРЫ] [СКРИПТ [АРГУМЕНТЫ...]]\n" \
	  "               kryntal -c КОМАНДА [ИМЯ [АРГУМЕНТЫ...]]\n\n" \
	  "Параметры:\n" \
	  "  -c КОМАНДА      выполнить КОМАНДУ и выйти\n" \
	  "  --lang ЯЗЫК     язык интерфейса: en или ru\n" \
	  "  -V, --version   показать версию и выйти\n" \
	  "  -h, --help      показать эту справку и выйти\n\n" \
	  "СКРИПТ с первой строкой #!/bin/sh, #!/bin/bash или любым другим\n" \
	  "интерпретатором передаётся этому интерпретатору; скрипт с\n" \
	  "#!/usr/bin/env kryntal или файл без шебанга выполняет сам Kryntal,\n" \
	  "кроме файлов *.sh и *.bash: они уходят в /bin/sh и bash.\n\n" \
	  "Окружение:\n" \
	  "  KRYNTAL_LANG    язык интерфейса: en или ru\n" \
	  "  KRYNTAL_CONFIG  путь к файлу конфигурации\n" \
	  "  KRYNTAL_HISTORY путь к файлу истории\n" \
	  "  KRYNTAL_THEMES  каталог с файлами тем\n\n" \
	  "Файл конфигурации по умолчанию: ~/.config/kryntal/config\n" \
	  "Файл истории по умолчанию: ~/.config/kryntal/history\n" \
	  "Каталог тем по умолчанию: ~/.config/kryntal/themes")

#endif
