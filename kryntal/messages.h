#ifndef KRYNTAL_MESSAGES_H
#define KRYNTAL_MESSAGES_H

#define MESSAGES(X) \
	X(M_WELCOME, \
	  "Kryntal {} - type 'help' for commands, 'exit' to quit.", \
	  "Kryntal {} - введите 'help' для списка команд, 'exit' для выхода.") \
	X(M_HELP_HEAD, "Built-in commands:", "Встроенные команды:") \
	X(M_HELP_HELP, "  help [COMMAND]      show this help or the details of a command", \
	  "  help [КОМАНДА]      показать справку или подробности о команде") \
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
	X(M_HELP_FLOW, "  flow [list|show|run] run a named scenario step by step", \
	  "  flow [list|show|run] выполнить именованный сценарий по шагам") \
	X(M_HELP_CONTEXT, "  context [use|auto]  show project, Git, profile and recent commands", \
	  "  context [use|auto]  показать проект, Git, профиль и последние команды") \
	X(M_HELP_FLOWS, "Flows: flow NAME { step ... } in the config or NAME.flow files; profiles: NAME.profile files", \
	  "Сценарии: flow NAME { шаг ... } в конфигурации или файлы NAME.flow; профили: файлы NAME.profile") \
	X(M_LINE, "{}", \
	  "{}") \
	X(M_ERR_FLOW_USAGE, "kryntal: flow: usage: flow [list | show NAME | run NAME]", \
	  "kryntal: flow: использование: flow [list | show ИМЯ | run ИМЯ]") \
	X(M_ERR_FLOW_NF, "kryntal: flow: '{}': no such flow", \
	  "kryntal: flow: '{}': такого сценария нет") \
	X(M_ERR_FLOW_NAME, "kryntal: flow: '{}': invalid flow name", \
	  "kryntal: flow: '{}': недопустимое имя сценария") \
	X(M_ERR_FLOW_EMPTY, "kryntal: flow: '{}': the flow has no steps", \
	  "kryntal: flow: '{}': в сценарии нет шагов") \
	X(M_ERR_FLOW_IO, "kryntal: flow: {}", \
	  "kryntal: flow: {}") \
	X(M_ERR_FLOW_TOO_MANY, "kryntal: flow: '{}': too many steps", \
	  "kryntal: flow: '{}': слишком много шагов") \
	X(M_ERR_FLOW_DEPTH, "kryntal: flow: nesting is too deep", \
	  "kryntal: flow: слишком глубокая вложенность") \
	X(M_FLOW_NONE, "No flows defined.", \
	  "Сценариев нет.") \
	X(M_FLOW_HINT, "Define 'flow NAME {' ... '}' in the config file or add NAME.flow files to {}", \
	  "Опишите 'flow ИМЯ {' ... '}' в файле конфигурации или добавьте файлы ИМЯ.flow в {}") \
	X(M_FLOW_LIST_HEAD, "Flows:", \
	  "Сценарии:") \
	X(M_FLOW_SRC_CONFIG, "config", \
	  "конфигурация") \
	X(M_FLOW_SRC_FILE, "file", \
	  "файл") \
	X(M_FLOW_UNIT, "steps", \
	  "шагов") \
	X(M_FLOW_SHOW, "Flow {}", \
	  "Сценарий {}") \
	X(M_FLOW_SOURCE, "Source: {}", \
	  "Источник: {}") \
	X(M_FLOW_START, "Flow {}", \
	  "Сценарий {}") \
	X(M_FLOW_OK, "ok", \
	  "ок") \
	X(M_FLOW_FAILED_STEP, "failed", \
	  "ошибка") \
	X(M_FLOW_DONE, "Flow completed: {}", \
	  "Сценарий выполнен: {}") \
	X(M_FLOW_FAIL, "Flow failed: {}", \
	  "Сценарий прерван: {}") \
	X(M_FLOW_STOPPED, "Flow stopped: {}", \
	  "Сценарий остановлен: {}") \
	X(M_FLOW_STEP_WORD, "step", \
	  "шаг") \
	X(M_ERR_CTX_USAGE, "kryntal: context: usage: context [list | use NAME | auto | off]", \
	  "kryntal: context: использование: context [list | use ИМЯ | auto | off]") \
	X(M_ERR_CTX_NF, "kryntal: context: '{}': no such profile", \
	  "kryntal: context: '{}': такого профиля нет") \
	X(M_ERR_CTX_NAME, "kryntal: context: '{}': invalid profile name", \
	  "kryntal: context: '{}': недопустимое имя профиля") \
	X(M_CTX_PROJECT, "Project:    {}", \
	  "Проект:      {}") \
	X(M_CTX_DIR, "Directory:  {}", \
	  "Каталог:     {}") \
	X(M_CTX_GIT, "Git:        {}", \
	  "Git:         {}") \
	X(M_CTX_PROFILE, "Profile:    {}", \
	  "Профиль:     {}") \
	X(M_CTX_VARS, "Variables:  {}", \
	  "Переменные:  {}") \
	X(M_CTX_RECENT, "Recent commands:", \
	  "Последние команды:") \
	X(M_CTX_UNIT, "variables", \
	  "переменных") \
	X(M_CTX_NONE, "none", \
	  "нет") \
	X(M_CTX_NOREPO, "not a repository", \
	  "не репозиторий") \
	X(M_CTX_GIT_UNKNOWN, "status unavailable", \
	  "статус недоступен") \
	X(M_CTX_CLEAN, "clean", \
	  "чисто") \
	X(M_CTX_DIRTY, "modified", \
	  "изменено") \
	X(M_CTX_STAGED, "staged", \
	  "в индексе") \
	X(M_CTX_UNTRACKED, "untracked files", \
	  "неотслеживаемые файлы") \
	X(M_CTX_DETACHED, "detached HEAD at {}", \
	  "отсоединённый HEAD на {}") \
	X(M_CTX_AUTO, "auto", \
	  "авто") \
	X(M_CTX_MANUAL, "manual", \
	  "вручную") \
	X(M_CTX_DISABLED, "off", \
	  "выключен") \
	X(M_CTX_ACTIVATED, "Profile active: {}", \
	  "Профиль включён: {}") \
	X(M_CTX_DEACTIVATED, "Profile inactive: {}", \
	  "Профиль выключен: {}") \
	X(M_CTX_AUTO_ON, "Automatic profile selection is on.", \
	  "Автовыбор профиля включён.") \
	X(M_CTX_OFF_SET, "Profiles are off for this session.", \
	  "Профили выключены для этого сеанса.") \
	X(M_CTX_LIST_HEAD, "Profiles (* marks the active one):", \
	  "Профили (* отмечает активный):") \
	X(M_CTX_LIST_NONE, "No profiles found in {}", \
	  "Профилей в {} не найдено") \
	X(M_CTX_MATCH, "match", \
	  "каталоги") \
	X(M_WARN_PROFILE_LINE, "kryntal: {}: invalid profile line, ignored", \
	  "kryntal: {}: некорректная строка профиля, пропущена") \
	X(M_WARN_PROFILE_READ, "kryntal: {}: cannot read the profile file", \
	  "kryntal: {}: не удаётся прочитать файл профиля") \
	X(M_CFG_CONTEXT, "context = {}", \
	  "context = {}") \
	X(M_HELP_MORE, \
	  "Type 'help COMMAND' for details; topics: syntax, editing, functions, recovery.", \
	  "Введите 'help КОМАНДА' для подробностей; темы: syntax, editing, functions, recovery.") \
	X(M_HELP_RETRY, \
	  "  retry [-s] [-y]     repeat the last failed command after confirmation", \
	  "  retry [-s] [-y]     повторить последнюю неудачную команду после подтверждения") \
	X(M_CFG_RECOVERY, \
	  "recovery = {}", \
	  "recovery = {}") \
	X(M_ERR_RETRY_NONE, \
	  "kryntal: retry: no failed command to repeat", \
	  "kryntal: retry: нет неудачной команды для повтора") \
	X(M_ERR_RETRY_USAGE, \
	  "kryntal: retry: usage: retry [-s | --show] [-y | --yes]", \
	  "kryntal: retry: использование: retry [-s | --show] [-y | --yes]") \
	X(M_ERR_RETRY_CD, \
	  "kryntal: retry: {}", \
	  "kryntal: retry: {}") \
	X(M_RETRY_RUN, \
	  "retry: {}", \
	  "retry: {}") \
	X(M_RETRY_IN_DIR, \
	  "retry: using the directory {}", \
	  "retry: используется каталог {}") \
	X(M_RETRY_SHOW, \
	  "Last failed command: {}", \
	  "Последняя неудачная команда: {}") \
	X(M_RETRY_SHOW_CTX, \
	  "Exit status {}, directory {}", \
	  "Код возврата {}, каталог {}") \
	X(M_ERR_HELP_NONE, \
	  "kryntal: help: no help for '{}'", \
	  "kryntal: help: нет справки для '{}'") \
	X(M_ERR_HELP_DID, \
	  "kryntal: help: no help for '{}'; did you mean '{}'?", \
	  "kryntal: help: нет справки для '{}'; возможно, имелось в виду '{}'?") \
	X(M_HELP_IS_ALIAS, \
	  "{} is an alias for '{}'.", \
	  "{} - алиас для '{}'.") \
	X(M_HELP_IS_FUNC, \
	  "{} is a shell function.", \
	  "{} - функция оболочки.") \
	X(M_HELP_IS_EXT, \
	  "{} is an external program: {}", \
	  "{} - внешняя программа: {}") \
	X(M_HELP_EXT_TRY, \
	  "Try '{} --help' or 'man {}' for details.", \
	  "Подробности: '{} --help' или 'man {}'.") \
	X(M_REC_DID_YOU, \
	  "  hint: did you mean '{}'?", \
	  "  подсказка: возможно, вы имели в виду '{}'?") \
	X(M_REC_DID_ANY, \
	  "  hint: did you mean one of: {}?", \
	  "  подсказка: возможно, вы имели в виду: {}?") \
	X(M_REC_SPLIT, \
	  "  hint: did you mean '{}'? (a space is missing)", \
	  "  подсказка: возможно, вы имели в виду '{}'? (не хватает пробела)") \
	X(M_REC_INSTALL, \
	  "  hint: '{}' is not installed or not in PATH; on Kryonux search for it with: kpkg search {}", \
	  "  подсказка: '{}' не установлена или её нет в PATH; в Kryonux найдите пакет так: kpkg search {}") \
	X(M_REC_USE_DOT, \
	  "  hint: '{}' is in the current directory; run it as ./{}", \
	  "  подсказка: '{}' лежит в текущем каталоге; запустите её как ./{}") \
	X(M_REC_DOT_CHMOD, \
	  "  hint: '{}' is in the current directory but is not executable; run: chmod u+x {}", \
	  "  подсказка: '{}' лежит в текущем каталоге, но не исполняемый; выполните: chmod u+x {}") \
	X(M_REC_IS_DIR_CD, \
	  "  hint: '{}' is a directory; to enter it use: cd {}", \
	  "  подсказка: '{}' - каталог; чтобы войти в него, выполните: cd {}") \
	X(M_REC_NO_INTERP, \
	  "  hint: the file '{}' exists, but its interpreter (the #! line) or a required loader is missing", \
	  "  подсказка: файл '{}' существует, но не найден его интерпретатор (строка #!) или нужный загрузчик") \
	X(M_REC_NOT_EXEC, \
	  "  hint: '{}' is not executable; run: chmod u+x {}  and then 'retry'", \
	  "  подсказка: '{}' не исполняемый файл; выполните: chmod u+x {}  и затем 'retry'") \
	X(M_REC_NOEXEC_FS, \
	  "  hint: '{}' has execute permission, but the system refused to run it; the file system may be mounted noexec or a parent directory is not searchable (check: ls -ld {})", \
	  "  подсказка: у '{}' есть право на исполнение, но система отказала в запуске; файловая система может быть смонтирована noexec или у родительского каталога нет права поиска (проверьте: ls -ld {})") \
	X(M_REC_DENIED_GEN, \
	  "  hint: permission denied for '{}'; check the owner and mode with: ls -l {}  if it needs administrator rights, repeat the command with doas (or sudo)", \
	  "  подсказка: доступ к '{}' запрещён; проверьте владельца и права: ls -l {}  если нужны права администратора, повторите команду через doas (или sudo)") \
	X(M_REC_NOEXEC_FMT, \
	  "  hint: '{}' is not a valid program for this system: a script without a #! line or a binary for another architecture", \
	  "  подсказка: '{}' не является программой для этой системы: это скрипт без строки #! или бинарный файл для другой архитектуры") \
	X(M_REC_TXTBSY, \
	  "  hint: '{}' is open for writing by another process; wait until it finishes, then 'retry'", \
	  "  подсказка: '{}' открыт на запись другим процессом; дождитесь его завершения и выполните 'retry'") \
	X(M_REC_E2BIG, \
	  "  hint: the argument list is too long; pass fewer files at once, or use find -exec ... + or xargs", \
	  "  подсказка: список аргументов слишком длинный; передавайте меньше файлов за раз или используйте find -exec ... + либо xargs") \
	X(M_REC_PATH_DID, \
	  "  hint: '{}' does not exist; did you mean '{}'?", \
	  "  подсказка: '{}' не существует; возможно, вы имели в виду '{}'?") \
	X(M_REC_PATH_CREATE, \
	  "  hint: '{}' does not exist; to create it run: mkdir -p {}", \
	  "  подсказка: '{}' не существует; чтобы создать его, выполните: mkdir -p {}") \
	X(M_REC_PATH_MISSING, \
	  "  hint: '{}' does not exist; check the spelling and the current directory (pwd)", \
	  "  подсказка: '{}' не существует; проверьте написание и текущий каталог (pwd)") \
	X(M_REC_PATH_FILE_CD, \
	  "  hint: '{}' is a file, not a directory; to go to the folder that contains it use: cd {}", \
	  "  подсказка: '{}' - файл, а не каталог; чтобы перейти в содержащую его папку, выполните: cd {}") \
	X(M_REC_PATH_NOTDIR, \
	  "  hint: '{}' is not a directory: a component of the path is a regular file", \
	  "  подсказка: '{}' не каталог: один из компонентов пути - обычный файл") \
	X(M_REC_PATH_DENIED, \
	  "  hint: permission denied for '{}'; check the owner and mode with: ls -ld {}  (every parent directory needs search permission); system locations need doas or sudo", \
	  "  подсказка: доступ к '{}' запрещён; проверьте владельца и права: ls -ld {}  (у каждого родительского каталога нужно право поиска); для системных мест нужен doas или sudo") \
	X(M_REC_WRITE_DENIED, \
	  "  hint: you cannot write to '{}'; use a location you own (your home directory or /tmp), fix the mode with chmod, or write as an administrator: cmd | doas tee FILE (a redirect always uses your own rights, even after doas or sudo)", \
	  "  подсказка: вы не можете писать в '{}'; выберите своё место (домашний каталог или /tmp), исправьте права через chmod или пишите от администратора: cmd | doas tee ФАЙЛ (перенаправление всегда выполняется с вашими правами, даже после doas или sudo)") \
	X(M_REC_READ_DENIED, \
	  "  hint: '{}' is not readable by you; check it with: ls -l {}  and use doas or sudo if administrator rights are intended", \
	  "  подсказка: '{}' недоступен вам для чтения; проверьте: ls -l {}  и используйте doas или sudo, если нужны права администратора") \
	X(M_REC_IS_DIR_W, \
	  "  hint: '{}' is a directory; redirect into a file inside it, for example {}/out.txt", \
	  "  подсказка: '{}' - каталог; перенаправляйте вывод в файл внутри него, например {}/out.txt") \
	X(M_REC_ROFS, \
	  "  hint: the file system of '{}' is read-only; remount it read-write or choose another location", \
	  "  подсказка: файловая система для '{}' доступна только для чтения; перемонтируйте её для записи или выберите другое место") \
	X(M_REC_LOOP, \
	  "  hint: '{}' goes through a symbolic link loop or a broken link; inspect it with: ls -l", \
	  "  подсказка: путь '{}' проходит через цикл символических ссылок или битую ссылку; проверьте: ls -l") \
	X(M_REC_NAMELONG, \
	  "  hint: the name or path '{}' is too long", \
	  "  подсказка: имя или путь '{}' слишком длинные") \
	X(M_REC_SIGNAL, \
	  "  hint: '{}' crashed: {}; check its input and recent changes, or run it under gdb", \
	  "  подсказка: '{}' аварийно завершилась: {}; проверьте входные данные и недавние изменения или запустите под gdb") \
	X(M_REC_KILLED, \
	  "  hint: '{}' was killed (SIGKILL), often by the out-of-memory killer; check memory with: free -h  and use fewer parallel jobs, for example make -j2", \
	  "  подсказка: '{}' убита (SIGKILL), часто из-за нехватки памяти; проверьте память: free -h  и уменьшите число параллельных задач, например make -j2") \
	X(M_REC_BE_HEADER, \
	  "  hint: the header '{}' is missing: install the development package that provides it (often named libNAME-dev or NAME-devel), then 'retry'", \
	  "  подсказка: не найден заголовочный файл '{}': установите пакет разработки, который его содержит (часто libNAME-dev или NAME-devel), затем выполните 'retry'") \
	X(M_REC_BE_UNDEF, \
	  "  hint: link error: the code of '{}' is not linked in; add the library that defines it (-lNAME after the sources) or the missing object file, then 'retry'", \
	  "  подсказка: ошибка линковки: код '{}' не подключён; добавьте библиотеку с ним (-lNAME после исходников) или недостающий объектный файл, затем выполните 'retry'") \
	X(M_REC_BE_NOLIB, \
	  "  hint: the linker cannot find the library '{}': install its development package (it provides lib{}.so), then 'retry'", \
	  "  подсказка: компоновщик не находит библиотеку '{}': установите её пакет разработки (он содержит lib{}.so), затем выполните 'retry'") \
	X(M_REC_BE_NORULE, \
	  "  hint: make needs '{}', but the file does not exist and no rule creates it: check the name and the directory, or generate it first (./configure, cmake)", \
	  "  подсказка: make требует '{}', но файла нет и нет правила для его создания: проверьте имя и каталог или сначала создайте его (./configure, cmake)") \
	X(M_REC_BE_SEP, \
	  "  hint: Makefile syntax error: a recipe line must start with a Tab character, not spaces", \
	  "  подсказка: синтаксическая ошибка Makefile: строка рецепта должна начинаться с символа Tab, а не с пробелов") \
	X(M_REC_BE_WERROR, \
	  "  hint: the warning '{}' is treated as an error because of -Werror: fix the code that triggers it, or drop -Werror to build anyway", \
	  "  подсказка: предупреждение '{}' считается ошибкой из-за -Werror: исправьте код, который его вызывает, или уберите -Werror") \
	X(M_REC_BE_IMPLICIT, \
	  "  hint: the function '{}' is used without a declaration: include the header that declares it or fix the name", \
	  "  подсказка: функция '{}' используется без объявления: подключите заголовок с ней или исправьте имя") \
	X(M_REC_BE_UNDECL, \
	  "  hint: '{}' is not declared: a typo in the name, a missing #include, or a variable used outside its scope", \
	  "  подсказка: '{}' не объявлено: опечатка в имени, не хватает #include или переменная используется вне своей области") \
	X(M_REC_BE_ICE, \
	  "  hint: the compiler crashed (internal compiler error): this is a compiler bug; try a lower -O level or another compiler version and report it", \
	  "  подсказка: компилятор аварийно завершился (internal compiler error): это ошибка компилятора; попробуйте меньший уровень -O или другую версию компилятора и сообщите о ней") \
	X(M_REC_BE_DISK, \
	  "  hint: the disk is full (No space left on device): free space, check it with: df -h", \
	  "  подсказка: диск заполнен (No space left on device): освободите место, проверьте: df -h") \
	X(M_REC_BE_MEM, \
	  "  hint: the build ran out of memory: check it with: free -h  and use fewer parallel jobs, for example make -j2", \
	  "  подсказка: сборке не хватило памяти: проверьте: free -h  и уменьшите число параллельных задач, например make -j2") \
	X(M_REC_BE_PERM, \
	  "  hint: the build was denied access to a file or directory (Permission denied): check the owner and mode of the path named above with ls -l; do not build in a directory owned by root", \
	  "  подсказка: сборке отказано в доступе к файлу или каталогу (Permission denied): проверьте владельца и права указанного выше пути командой ls -l; не собирайте в каталоге, принадлежащем root") \
	X(M_REC_BE_PKG, \
	  "  hint: pkg-config cannot find the package '{}': install its development package; for a non-standard prefix set PKG_CONFIG_PATH", \
	  "  подсказка: pkg-config не находит пакет '{}': установите его пакет разработки; для нестандартного префикса задайте PKG_CONFIG_PATH") \
	X(M_REC_BE_CMAKEDEP, \
	  "  hint: CMake could not find '{}': install its development package or point CMAKE_PREFIX_PATH at it, then 'retry'", \
	  "  подсказка: CMake не нашёл '{}': установите его пакет разработки или укажите путь в CMAKE_PREFIX_PATH, затем выполните 'retry'") \
	X(M_REC_BE_NOCC, \
	  "  hint: there is no working C compiler or linker: install one (for example gcc or clang) together with the libc development files, then 'retry'", \
	  "  подсказка: нет рабочего компилятора C или компоновщика: установите его (например gcc или clang) вместе с файлами разработки libc, затем выполните 'retry'") \
	X(M_REC_BE_NOTFOUND, \
	  "  hint: the build runs '{}', but it is not installed or not in PATH: install it, then 'retry'", \
	  "  подсказка: сборка запускает '{}', но программа не установлена или её нет в PATH: установите её и выполните 'retry'") \
	X(M_REC_BE_NOSRC, \
	  "  hint: the compiler was given '{}', which does not exist: check the file name and the directory", \
	  "  подсказка: компилятору передан '{}', которого нет: проверьте имя файла и каталог") \
	X(M_REC_BE_NPMDEPS, \
	  "  hint: npm cannot resolve conflicting dependency versions (ERESOLVE): read the conflict above and align the versions; --legacy-peer-deps only hides it", \
	  "  подсказка: npm не может согласовать версии зависимостей (ERESOLVE): прочитайте конфликт выше и согласуйте версии; --legacy-peer-deps лишь прячет его") \
	X(M_REC_BE_NET, \
	  "  hint: the build could not reach the network (name resolution or connection failed): check the connection, then 'retry'", \
	  "  подсказка: сборка не смогла обратиться к сети (не разрешилось имя или нет соединения): проверьте подключение и выполните 'retry'") \
	X(M_RETRY_PROFILE, \
	  "Profile: {}", \
	  "Профиль: {}") \
	X(M_RETRY_NOPROFILE, \
	  "(none)", \
	  "(нет)") \
	X(M_RETRY_REASON, \
	  "Reason: {}", \
	  "Причина: {}") \
	X(M_RETRY_ENV, \
	  "Environment: {}", \
	  "Окружение: {}") \
	X(M_RETRY_DRIFT_PROFILE, \
	  "note: the active profile changed since the failure (then {}, now {})", \
	  "заметка: активный профиль изменился после сбоя (было {}, стало {})") \
	X(M_RETRY_DRIFT_ENV, \
	  "note: these variables differ from the failure time: {}", \
	  "заметка: эти переменные отличаются от момента сбоя: {}") \
	X(M_RETRY_ASK, \
	  "Run it again? [y/N] ", \
	  "Запустить снова? [y/N] ") \
	X(M_RETRY_CANCEL, \
	  "retry: cancelled", \
	  "retry: отменено") \
	X(M_REC_BUILD_FAILED, \
	  "  hint: build failed (exit status {}); the cause was not recognised, so none is guessed: read the first error reported above, then run 'retry'", \
	  "  подсказка: сборка завершилась ошибкой (код {}); причина не определена, поэтому предположений нет: прочитайте первую ошибку выше, затем выполните 'retry'") \
	X(M_REC_BUILD_NOMAKE, \
	  "  hint: no Makefile in this directory; go to the project root with cd, or look for CMakeLists.txt, configure or meson.build", \
	  "  подсказка: в этом каталоге нет Makefile; перейдите в корень проекта через cd или поищите CMakeLists.txt, configure или meson.build") \
	X(M_REC_BUILD_CMAKE, \
	  "  hint: no Makefile here, but CMakeLists.txt exists; configure first: cmake -S . -B build && cmake --build build", \
	  "  подсказка: Makefile нет, но есть CMakeLists.txt; сначала настройте проект: cmake -S . -B build && cmake --build build") \
	X(M_REC_BUILD_CONFIGURE, \
	  "  hint: no Makefile here, but ./configure exists; run ./configure first, then make", \
	  "  подсказка: Makefile нет, но есть ./configure; сначала выполните ./configure, затем make") \
	X(M_REC_BUILD_AUTOGEN, \
	  "  hint: no Makefile here, but a bootstrap script exists; run ./autogen.sh (or autoreconf -i), then ./configure and make", \
	  "  подсказка: Makefile нет, но есть скрипт начальной настройки; выполните ./autogen.sh (или autoreconf -i), затем ./configure и make") \
	X(M_REC_BUILD_MESON, \
	  "  hint: no Makefile here, but meson.build exists; configure first: meson setup build && ninja -C build", \
	  "  подсказка: Makefile нет, но есть meson.build; сначала настройте проект: meson setup build && ninja -C build") \
	X(M_REC_BUILD_JOBS, \
	  "  hint: parallel jobs interleave the output and hide the first error; repeat with: make -j1  (exit status {})", \
	  "  подсказка: параллельные задачи перемешивают вывод и прячут первую ошибку; повторите так: make -j1  (код {})") \
	X(M_REC_BUILD_NONINJA, \
	  "  hint: no build.ninja in this directory; configure with meson setup build or cmake -G Ninja -B build, then use ninja -C build", \
	  "  подсказка: в этом каталоге нет build.ninja; настройте проект: meson setup build или cmake -G Ninja -B build, затем ninja -C build") \
	X(M_REC_BUILD_NOCMAKE, \
	  "  hint: no CMakeLists.txt in this directory; give the source directory (cmake -S SRC -B build) or cd to the project root", \
	  "  подсказка: в этом каталоге нет CMakeLists.txt; укажите каталог с исходниками (cmake -S SRC -B build) или перейдите в корень проекта") \
	X(M_REC_BUILD_CMAKEFAIL, \
	  "  hint: CMake failed; the cause was not recognised, so none is guessed: read the first 'CMake Error' above, then 'retry'", \
	  "  подсказка: CMake завершился ошибкой; причина не определена, поэтому предположений нет: прочитайте первую 'CMake Error' выше, затем выполните 'retry'") \
	X(M_REC_BUILD_CC, \
	  "  hint: compilation failed (exit status {}); the cause was not recognised, so none is guessed: read the first compiler message above, then 'retry'", \
	  "  подсказка: компиляция не удалась (код {}); причина не определена, поэтому предположений нет: прочитайте первое сообщение компилятора выше, затем выполните 'retry'") \
	X(M_REC_BUILD_NOPROJECT, \
	  "  hint: no {} in this directory; cd to the project root first", \
	  "  подсказка: в этом каталоге нет {}; сначала перейдите в корень проекта") \
	X(M_REC_BUILD_CONFIGFAIL, \
	  "  hint: ./configure failed; the cause was not recognised, so none is guessed: the reason is at the end of config.log, then 'retry'", \
	  "  подсказка: ./configure завершился ошибкой; причина не определена, поэтому предположений нет: причина в конце config.log, затем выполните 'retry'") \
	X(M_REC_BUILD_CARGO, \
	  "  hint: cargo failed (exit status {}); the cause was not recognised, so none is guessed: read the first error above ('cargo check' is quicker, RUST_BACKTRACE=1 shows where a panic came from)", \
	  "  подсказка: cargo завершился ошибкой (код {}); причина не определена, поэтому предположений нет: прочитайте первую ошибку выше ('cargo check' быстрее, RUST_BACKTRACE=1 покажет источник паники)") \
	X(M_REC_BUILD_NPM, \
	  "  hint: {} failed (exit status {}); the cause was not recognised, so none is guessed: read the first error above, then 'retry'", \
	  "  подсказка: {} завершился ошибкой (код {}); причина не определена, поэтому предположений нет: прочитайте первую ошибку выше, затем выполните 'retry'") \
	X(M_HP_HELP, \
	  "help - show the command list or the details of a command\n" \
	  "\n" \
	  "Usage: help [COMMAND | TOPIC]...\n" \
	  "\n" \
	  "Without arguments help lists the built-in commands. With a name it shows\n" \
	  "a detailed page: usage, behaviour and examples. For an alias, a function\n" \
	  "or an external program it says what the name is and where to look next,\n" \
	  "and a misspelled name gets a suggestion. Press Tab after 'help ' to\n" \
	  "complete command and topic names.\n" \
	  "\n" \
	  "Topics: syntax, editing, functions, recovery\n" \
	  "\n" \
	  "Examples:\n" \
	  "  help cd\n" \
	  "  help retry history\n" \
	  "  help recovery", \
	  "help - показать список команд или подробности о команде\n" \
	  "\n" \
	  "Использование: help [КОМАНДА | ТЕМА]...\n" \
	  "\n" \
	  "Без аргументов help выводит список встроенных команд. С именем показывает\n" \
	  "подробную страницу: использование, поведение и примеры. Для алиаса,\n" \
	  "функции или внешней программы сообщает, что это такое и где искать\n" \
	  "дальше, а при опечатке предлагает похожее имя. Нажмите Tab после 'help ',\n" \
	  "чтобы дополнить имя команды или темы.\n" \
	  "\n" \
	  "Темы: syntax, editing, functions, recovery\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  help cd\n" \
	  "  help retry history\n" \
	  "  help recovery") \
	X(M_HP_EXIT, \
	  "exit - leave the shell\n" \
	  "\n" \
	  "Usage: exit [CODE]\n" \
	  "\n" \
	  "Leaves Kryntal with the exit status CODE (a number; only the low 8 bits\n" \
	  "are used). Without CODE the status of the last command is used. A CODE\n" \
	  "that is not a number is an error: the shell still exits, with status 2.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  exit\n" \
	  "  exit 3", \
	  "exit - выйти из оболочки\n" \
	  "\n" \
	  "Использование: exit [КОД]\n" \
	  "\n" \
	  "Завершает Kryntal с кодом возврата КОД (число; используются младшие\n" \
	  "8 бит). Без КОДА берётся код последней команды. КОД, не являющийся числом,\n" \
	  "- ошибка: оболочка всё равно завершается, с кодом 2.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  exit\n" \
	  "  exit 3") \
	X(M_HP_CD, \
	  "cd - change the working directory\n" \
	  "\n" \
	  "Usage: cd [DIR | -]\n" \
	  "\n" \
	  "Without an argument cd goes to $HOME. 'cd -' returns to the previous\n" \
	  "directory ($OLDPWD) and prints it. $PWD and $OLDPWD are updated, and a\n" \
	  "project profile that matches the new directory is applied (see: help\n" \
	  "context). If the directory cannot be entered, Recovery suggests a close\n" \
	  "name or the likely cause (see: help recovery).\n" \
	  "\n" \
	  "Examples:\n" \
	  "  cd ~/src\n" \
	  "  cd ..\n" \
	  "  cd -", \
	  "cd - сменить рабочий каталог\n" \
	  "\n" \
	  "Использование: cd [КАТАЛОГ | -]\n" \
	  "\n" \
	  "Без аргумента cd переходит в $HOME. 'cd -' возвращает в предыдущий каталог\n" \
	  "($OLDPWD) и выводит его. Переменные $PWD и $OLDPWD обновляются, а профиль\n" \
	  "проекта, подходящий новому каталогу, применяется (см.: help context).\n" \
	  "Если войти в каталог не удалось, Recovery предложит похожее имя или\n" \
	  "назовёт вероятную причину (см.: help recovery).\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  cd ~/src\n" \
	  "  cd ..\n" \
	  "  cd -") \
	X(M_HP_PWD, \
	  "pwd - print the working directory\n" \
	  "\n" \
	  "Usage: pwd\n" \
	  "\n" \
	  "Prints the absolute path of the current directory.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  pwd\n" \
	  "  echo \"in $(pwd)\"", \
	  "pwd - показать рабочий каталог\n" \
	  "\n" \
	  "Использование: pwd\n" \
	  "\n" \
	  "Выводит абсолютный путь текущего каталога.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  pwd\n" \
	  "  echo \"in $(pwd)\"") \
	X(M_HP_EXPORT, \
	  "export - export variables to the environment\n" \
	  "\n" \
	  "Usage: export [-p] [NAME[=VALUE]...]\n" \
	  "\n" \
	  "'export NAME=VALUE' sets the variable and passes it to every program that\n" \
	  "Kryntal starts. 'export NAME' exports a variable that already exists.\n" \
	  "Without arguments, or with -p, export lists the exported variables in a\n" \
	  "sorted, quoted form. A name must start with a letter or '_' and contain\n" \
	  "only letters, digits and '_'.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  export EDITOR=nano\n" \
	  "  export PATH=\"$HOME/bin:$PATH\"\n" \
	  "  export -p", \
	  "export - передать переменные в окружение\n" \
	  "\n" \
	  "Использование: export [-p] [ИМЯ[=ЗНАЧЕНИЕ]...]\n" \
	  "\n" \
	  "'export ИМЯ=ЗНАЧЕНИЕ' задаёт переменную и передаёт её каждой программе,\n" \
	  "которую запускает Kryntal. 'export ИМЯ' экспортирует уже существующую\n" \
	  "переменную. Без аргументов или с -p export выводит экспортированные\n" \
	  "переменные в отсортированном виде с кавычками. Имя должно начинаться\n" \
	  "с буквы или '_' и состоять из букв, цифр и '_'.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  export EDITOR=nano\n" \
	  "  export PATH=\"$HOME/bin:$PATH\"\n" \
	  "  export -p") \
	X(M_HP_UNSET, \
	  "unset - remove variables or functions\n" \
	  "\n" \
	  "Usage: unset [-v | -f] NAME...\n" \
	  "\n" \
	  "-v (the default) removes variables, -f removes shell functions. Names\n" \
	  "that do not exist are ignored; an invalid name is an error.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  unset EDITOR\n" \
	  "  unset -f mkcd", \
	  "unset - удалить переменные или функции\n" \
	  "\n" \
	  "Использование: unset [-v | -f] ИМЯ...\n" \
	  "\n" \
	  "-v (по умолчанию) удаляет переменные, -f удаляет функции оболочки.\n" \
	  "Несуществующие имена игнорируются; недопустимое имя - ошибка.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  unset EDITOR\n" \
	  "  unset -f mkcd") \
	X(M_HP_ENV, \
	  "env - print the environment\n" \
	  "\n" \
	  "Usage: env\n" \
	  "       env [NAME=VALUE...] COMMAND [ARG...]\n" \
	  "\n" \
	  "Without arguments env prints the exported variables. With arguments the\n" \
	  "external env program is started, so 'env VAR=1 command' runs the command\n" \
	  "with a changed environment.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  env\n" \
	  "  env LANG=C ls", \
	  "env - показать окружение\n" \
	  "\n" \
	  "Использование: env\n" \
	  "               env [ИМЯ=ЗНАЧЕНИЕ...] КОМАНДА [АРГУМЕНТ...]\n" \
	  "\n" \
	  "Без аргументов env выводит экспортированные переменные. С аргументами\n" \
	  "запускается внешняя программа env, поэтому 'env VAR=1 команда' выполняет\n" \
	  "команду с изменённым окружением.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  env\n" \
	  "  env LANG=C ls") \
	X(M_HP_ALIAS, \
	  "alias - define aliases or list them\n" \
	  "\n" \
	  "Usage: alias [-p] [NAME[=VALUE]...]\n" \
	  "\n" \
	  "'alias' or 'alias -p' lists every alias, 'alias NAME' shows one and\n" \
	  "'alias NAME=VALUE' defines it. An alias is expanded where a command may\n" \
	  "start: at the beginning of a line and after |, &&, ||, ; and variable\n" \
	  "assignments. It never expands itself and quoted words are left alone.\n" \
	  "To keep aliases between sessions add 'alias NAME = VALUE' lines to the\n" \
	  "config file.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  alias ll='ls -l'\n" \
	  "  alias gs='git status'\n" \
	  "  alias ll", \
	  "alias - задать алиасы или показать их\n" \
	  "\n" \
	  "Использование: alias [-p] [ИМЯ[=ЗНАЧЕНИЕ]...]\n" \
	  "\n" \
	  "'alias' или 'alias -p' выводит все алиасы, 'alias ИМЯ' показывает один,\n" \
	  "'alias ИМЯ=ЗНАЧЕНИЕ' задаёт его. Алиас раскрывается там, где может начаться\n" \
	  "команда: в начале строки и после |, &&, ||, ; и присваиваний переменных.\n" \
	  "Он никогда не раскрывает сам себя, а слова в кавычках не трогает. Чтобы\n" \
	  "сохранить алиасы между сеансами, добавьте строки 'alias ИМЯ = ЗНАЧЕНИЕ'\n" \
	  "в файл конфигурации.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  alias ll='ls -l'\n" \
	  "  alias gs='git status'\n" \
	  "  alias ll") \
	X(M_HP_UNALIAS, \
	  "unalias - remove aliases\n" \
	  "\n" \
	  "Usage: unalias [-a] NAME...\n" \
	  "\n" \
	  "Removes the named aliases; -a removes all of them. An unknown name is\n" \
	  "reported as an error.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  unalias ll\n" \
	  "  unalias -a", \
	  "unalias - удалить алиасы\n" \
	  "\n" \
	  "Использование: unalias [-a] ИМЯ...\n" \
	  "\n" \
	  "Удаляет указанные алиасы; -a удаляет все. Неизвестное имя считается\n" \
	  "ошибкой.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  unalias ll\n" \
	  "  unalias -a") \
	X(M_HP_RETURN, \
	  "return - leave a function\n" \
	  "\n" \
	  "Usage: return [CODE]\n" \
	  "\n" \
	  "Ends the current function and gives CODE as its status (the status of the\n" \
	  "last command when CODE is omitted). See: help functions.\n" \
	  "\n" \
	  "Example:\n" \
	  "  check() { test -f \"$1\" || return 3; echo found; }", \
	  "return - выйти из функции\n" \
	  "\n" \
	  "Использование: return [КОД]\n" \
	  "\n" \
	  "Завершает текущую функцию и возвращает КОД как её код возврата (код\n" \
	  "последней команды, если КОД опущен). См.: help functions.\n" \
	  "\n" \
	  "Пример:\n" \
	  "  check() { test -f \"$1\" || return 3; echo found; }") \
	X(M_HP_LOCAL, \
	  "local - declare a function variable\n" \
	  "\n" \
	  "Usage: local NAME[=VALUE]...\n" \
	  "\n" \
	  "Inside a function creates a variable whose previous value, or absence, is\n" \
	  "restored when the function returns. Without a value the variable starts\n" \
	  "empty.\n" \
	  "\n" \
	  "Example:\n" \
	  "  count() { local n=$#; echo \"$n arguments\"; }", \
	  "local - объявить переменную функции\n" \
	  "\n" \
	  "Использование: local ИМЯ[=ЗНАЧЕНИЕ]...\n" \
	  "\n" \
	  "Внутри функции создаёт переменную, прежнее значение (или отсутствие)\n" \
	  "которой восстанавливается при выходе из функции. Без значения переменная\n" \
	  "начинается пустой.\n" \
	  "\n" \
	  "Пример:\n" \
	  "  count() { local n=$#; echo \"$n arguments\"; }") \
	X(M_HP_COLON, \
	  ": - do nothing\n" \
	  "\n" \
	  "Usage: : [ARG...]\n" \
	  "\n" \
	  "Does nothing and succeeds with status 0. Handy as a placeholder in a\n" \
	  "function body or in a condition that must always be true.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  todo() { :; }\n" \
	  "  : > notes.txt", \
	  ": - ничего не делать\n" \
	  "\n" \
	  "Использование: : [АРГУМЕНТ...]\n" \
	  "\n" \
	  "Ничего не делает и завершается с кодом 0. Удобна как заглушка в теле\n" \
	  "функции или в условии, которое всегда должно быть истинным.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  todo() { :; }\n" \
	  "  : > notes.txt") \
	X(M_HP_ECHO, \
	  "echo - print the arguments\n" \
	  "\n" \
	  "Usage: echo [-n] [ARG...]\n" \
	  "\n" \
	  "Prints the arguments separated by single spaces, followed by a newline.\n" \
	  "-n leaves the newline out. Backslash sequences are not interpreted; use\n" \
	  "quotes to keep spacing as typed.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  echo hello world\n" \
	  "  echo -n \"no newline\"\n" \
	  "  echo \"$HOME\"", \
	  "echo - вывести аргументы\n" \
	  "\n" \
	  "Использование: echo [-n] [АРГУМЕНТ...]\n" \
	  "\n" \
	  "Выводит аргументы через одиночные пробелы и перевод строки. -n убирает\n" \
	  "перевод строки. Обратные косые черты не обрабатываются; чтобы сохранить\n" \
	  "пробелы как есть, используйте кавычки.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  echo hello world\n" \
	  "  echo -n \"no newline\"\n" \
	  "  echo \"$HOME\"") \
	X(M_HP_LANG, \
	  "lang - show or switch the interface language\n" \
	  "\n" \
	  "Usage: lang [en | ru]\n" \
	  "\n" \
	  "Without an argument shows the current language. 'lang ru' switches for\n" \
	  "this session only. English is the default for every message, including\n" \
	  "help and Recovery hints. To make Russian permanent put 'lang = ru' in the\n" \
	  "config file; the KRYNTAL_LANG variable and the --lang option override the\n" \
	  "file.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  lang\n" \
	  "  lang ru", \
	  "lang - показать или сменить язык интерфейса\n" \
	  "\n" \
	  "Использование: lang [en | ru]\n" \
	  "\n" \
	  "Без аргумента показывает текущий язык. 'lang ru' переключает язык только\n" \
	  "на этот сеанс. По умолчанию все сообщения, включая справку и подсказки\n" \
	  "Recovery, выводятся на английском. Чтобы русский язык был постоянным,\n" \
	  "добавьте 'lang = ru' в файл конфигурации; переменная KRYNTAL_LANG и\n" \
	  "параметр --lang важнее файла.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  lang\n" \
	  "  lang en") \
	X(M_HP_CONFIG, \
	  "config - show the active configuration\n" \
	  "\n" \
	  "Usage: config\n" \
	  "\n" \
	  "Prints the config file path and what is in effect: language and where it\n" \
	  "came from, prompt and colours, Git, highlight, suggest, context, recovery,\n" \
	  "the history file and the number of aliases and functions. Values are\n" \
	  "changed in the config file (a commented copy is installed as\n" \
	  "config.example); restart Kryntal to apply them.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  config\n" \
	  "  KRYNTAL_CONFIG=/tmp/test.cfg kryntal", \
	  "config - показать действующую конфигурацию\n" \
	  "\n" \
	  "Использование: config\n" \
	  "\n" \
	  "Выводит путь к файлу конфигурации и действующие настройки: язык и его\n" \
	  "источник, приглашение и цвета, Git, highlight, suggest, context, recovery,\n" \
	  "файл истории и число алиасов и функций. Значения меняются в файле\n" \
	  "конфигурации (закомментированный образец ставится как config.example);\n" \
	  "чтобы применить их, перезапустите Kryntal.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  config\n" \
	  "  KRYNTAL_CONFIG=/tmp/test.cfg kryntal") \
	X(M_HP_HISTORY, \
	  "history - show or clear the command history\n" \
	  "\n" \
	  "Usage: history [N | clear]\n" \
	  "\n" \
	  "Lists the entries as number, date and time, rc=STATUS, duration and the\n" \
	  "command. N shows only the last N entries; 'history clear' empties the\n" \
	  "file. Only interactive sessions record commands, in\n" \
	  "~/.config/kryntal/history (KRYNTAL_HISTORY overrides the path). Ctrl+R\n" \
	  "searches the history while you type.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  history\n" \
	  "  history 20\n" \
	  "  history clear", \
	  "history - показать или очистить историю команд\n" \
	  "\n" \
	  "Использование: history [N | clear]\n" \
	  "\n" \
	  "Выводит записи: номер, дата и время, rc=КОД, длительность и команда.\n" \
	  "N показывает только последние N записей; 'history clear' очищает файл.\n" \
	  "Команды записывают только интерактивные сеансы, в\n" \
	  "~/.config/kryntal/history (путь меняет KRYNTAL_HISTORY). Ctrl+R ищет\n" \
	  "по истории во время набора.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  history\n" \
	  "  history 20\n" \
	  "  history clear") \
	X(M_HP_PROMPT, \
	  "prompt - preview the prompt\n" \
	  "\n" \
	  "Usage: prompt [-c]\n" \
	  "\n" \
	  "Renders the prompt the way the next one will look, using the last exit\n" \
	  "status. -c forces colours (otherwise they are used only on a colour\n" \
	  "terminal). The prompt is set with 'prompt = ...' in the\n" \
	  "config file; see config.example for the % codes.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  prompt\n" \
	  "  prompt -c", \
	  "prompt - предпросмотр приглашения\n" \
	  "\n" \
	  "Использование: prompt [-c]\n" \
	  "\n" \
	  "Показывает приглашение так, как будет выглядеть следующее, с учётом\n" \
	  "последнего кода возврата. -c включает цвета принудительно (иначе они\n" \
	  "только на цветном терминале). Приглашение задаётся\n" \
	  "строкой 'prompt = ...' в файле конфигурации; коды % смотрите в\n" \
	  "config.example.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  prompt\n" \
	  "  prompt -c") \
	X(M_HP_THEME, \
	  "theme - list the colour themes or switch the theme\n" \
	  "\n" \
	  "Usage: theme [NAME]\n" \
	  "\n" \
	  "Without an argument lists the available themes. 'theme NAME' switches to\n" \
	  "one for the current session. Themes are NAME.theme files in\n" \
	  "~/.config/kryntal/themes or the system themes directory; 'theme = NAME'\n" \
	  "in the config file makes the choice permanent.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  theme\n" \
	  "  theme tokyo-night", \
	  "theme - показать цветовые темы или сменить тему\n" \
	  "\n" \
	  "Использование: theme [ИМЯ]\n" \
	  "\n" \
	  "Без аргумента выводит доступные темы. 'theme ИМЯ' переключает тему на\n" \
	  "текущий сеанс. Темы - файлы ИМЯ.theme в ~/.config/kryntal/themes или\n" \
	  "в системном каталоге тем; строка 'theme = ИМЯ' в файле конфигурации\n" \
	  "делает выбор постоянным.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  theme\n" \
	  "  theme tokyo-night") \
	X(M_HP_FLOW, \
	  "flow - run a named scenario step by step\n" \
	  "\n" \
	  "Usage: flow [list | show NAME | run NAME]\n" \
	  "\n" \
	  "A flow is a list of command lines. Define it in the config file as\n" \
	  "'flow NAME { step ... }' or as a NAME.flow file in\n" \
	  "~/.config/kryntal/flows, one step per line. 'flow' or 'flow list' lists\n" \
	  "the flows, 'flow show NAME' prints the steps and 'flow run NAME' runs\n" \
	  "them in order, stopping at the first failure and reporting its step.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  flow list\n" \
	  "  flow run build", \
	  "flow - запустить именованный сценарий по шагам\n" \
	  "\n" \
	  "Использование: flow [list | show ИМЯ | run ИМЯ]\n" \
	  "\n" \
	  "Сценарий - это список командных строк. Задайте его в файле конфигурации\n" \
	  "как 'flow ИМЯ { шаг ... }' или файлом ИМЯ.flow в ~/.config/kryntal/flows,\n" \
	  "по одному шагу в строке. 'flow' или 'flow list' выводит сценарии,\n" \
	  "'flow show ИМЯ' показывает шаги, 'flow run ИМЯ' выполняет их по порядку и\n" \
	  "останавливается на первой ошибке, сообщая её шаг.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  flow list\n" \
	  "  flow run build") \
	X(M_HP_CONTEXT, \
	  "context - show or control the project context\n" \
	  "\n" \
	  "Usage: context [list | use NAME | auto | off]\n" \
	  "\n" \
	  "Without arguments shows the project, Git state, the active profile and\n" \
	  "the recent commands with their status. A profile (a NAME.profile file in\n" \
	  "~/.config/kryntal/profiles with 'match = DIR' lines) sets variables when\n" \
	  "you enter a matching directory. 'list' shows the profiles, 'use NAME'\n" \
	  "pins one, 'auto' returns to choosing by directory and 'off' switches the\n" \
	  "profile off until 'context auto' or 'context use'.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  context\n" \
	  "  context list\n" \
	  "  context use demo", \
	  "context - показать контекст проекта или управлять им\n" \
	  "\n" \
	  "Использование: context [list | use ИМЯ | auto | off]\n" \
	  "\n" \
	  "Без аргументов показывает проект, состояние Git, активный профиль и\n" \
	  "последние команды с их кодами. Профиль (файл ИМЯ.profile в\n" \
	  "~/.config/kryntal/profiles со строками 'match = КАТАЛОГ') задаёт\n" \
	  "переменные при входе в подходящий каталог. 'list' показывает профили,\n" \
	  "'use ИМЯ' закрепляет один, 'auto' возвращает выбор по каталогу, 'off'\n" \
	  "выключает профиль до 'context auto' или 'context use'.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  context\n" \
	  "  context list\n" \
	  "  context use demo") \
	X(M_HP_VERSION, \
	  "version - print the version\n" \
	  "\n" \
	  "Usage: version\n" \
	  "\n" \
	  "Prints the Kryntal version. 'kryntal --version' does the same from outside.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  version\n" \
	  "  kryntal --version", \
	  "version - показать версию\n" \
	  "\n" \
	  "Использование: version\n" \
	  "\n" \
	  "Выводит версию Kryntal. То же делает 'kryntal --version' снаружи.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  version\n" \
	  "  kryntal --version") \
	X(M_HP_RETRY, \
	  "retry - repeat the last failed command\n" \
	  "\n" \
	  "Usage: retry [-s | --show] [-y | --yes]\n" \
	  "\n" \
	  "Shows the last command line that ended with a non-zero status together\n" \
	  "with its context: the exit status, the directory where it ran, the\n" \
	  "project profile that was active, the reason when the program could not\n" \
	  "be started, and the variables the profile had set (values of names\n" \
	  "containing KEY, TOKEN, SECRET, PASS, AUTH or CRED are hidden). If the\n" \
	  "profile or those variables changed since, a note says so. Then retry\n" \
	  "asks 'Run it again? [y/N]' and runs the command exactly as it was typed\n" \
	  "only after 'y'; any other answer cancels and keeps the command. In piped\n" \
	  "input the answer is the next input line.\n" \
	  "\n" \
	  "  -s, --show  only show the stored command and context\n" \
	  "  -y, --yes   skip the question and run at once\n" \
	  "\n" \
	  "The command runs in its original directory; retry enters it for the run\n" \
	  "and brings you back afterwards (unless the command changed the directory\n" \
	  "itself). A successful retry forgets the command; a failed one keeps it.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  retry\n" \
	  "  retry -s\n" \
	  "  retry -y", \
	  "retry - повторить последнюю неудачную команду\n" \
	  "\n" \
	  "Использование: retry [-s | --show] [-y | --yes]\n" \
	  "\n" \
	  "Показывает последнюю командную строку, завершившуюся с ненулевым кодом,\n" \
	  "вместе с контекстом: код возврата, каталог запуска, активный профиль\n" \
	  "проекта, причину, если программу не удалось запустить, и переменные,\n" \
	  "заданные профилем (значения имён с KEY, TOKEN, SECRET, PASS, AUTH или\n" \
	  "CRED скрываются). Если профиль или эти переменные изменились, заметка\n" \
	  "об этом выводится. Затем retry спрашивает 'Запустить снова? [y/N]' и\n" \
	  "запускает команду в точности как она была введена только после 'y';\n" \
	  "любой другой ответ отменяет запуск и сохраняет команду. В конвейерном\n" \
	  "вводе ответом служит следующая строка ввода.\n" \
	  "\n" \
	  "  -s, --show  только показать сохранённую команду и контекст\n" \
	  "  -y, --yes   не спрашивать и запустить сразу\n" \
	  "\n" \
	  "Команда выполняется в исходном каталоге; retry входит в него на время\n" \
	  "запуска и возвращает вас обратно (если команда сама не сменила каталог).\n" \
	  "Успешный retry забывает команду, неудачный сохраняет её.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  retry\n" \
	  "  retry -s\n" \
	  "  retry -y") \
	X(M_HP_SYNTAX, \
	  "syntax - quoting, variables, pipes and redirects\n" \
	  "\n" \
	  "Quoting     'text' keeps everything literally; \"text\" allows $VAR; a\n" \
	  "            backslash escapes the next character; # starts a comment.\n" \
	  "Variables   $VAR ${VAR} $? (last status) $$ (process id) ~ (home);\n" \
	  "            NAME=value sets a shell variable, NAME=value cmd sets it for\n" \
	  "            one command.\n" \
	  "Pipes       a | b   a && b (only on success)   a || b (only on failure)\n" \
	  "            a ; b (always)\n" \
	  "Redirects   > file   >> file   < file   2> file   2>&1   N>&M\n" \
	  "\n" \
	  "Examples:\n" \
	  "  grep -r TODO . | head -5\n" \
	  "  make 2>&1 | tee build.log\n" \
	  "  test -f x && echo yes || echo no", \
	  "syntax - кавычки, переменные, конвейеры и перенаправления\n" \
	  "\n" \
	  "Кавычки         'текст' сохраняет всё как есть; \"текст\" допускает $VAR;\n" \
	  "                обратная косая черта экранирует следующий символ;\n" \
	  "                # начинает комментарий.\n" \
	  "Переменные      $VAR ${VAR} $? (последний код) $$ (номер процесса)\n" \
	  "                ~ (домашний каталог); ИМЯ=значение задаёт переменную\n" \
	  "                оболочки, ИМЯ=значение cmd - для одной команды.\n" \
	  "Конвейеры       a | b   a && b (только при успехе)\n" \
	  "                a || b (только при неудаче)   a ; b (всегда)\n" \
	  "Перенаправления > файл   >> файл   < файл   2> файл   2>&1   N>&M\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  grep -r TODO . | head -5\n" \
	  "  make 2>&1 | tee build.log\n" \
	  "  test -f x && echo yes || echo no") \
	X(M_HP_EDITING, \
	  "editing - the line editor\n" \
	  "\n" \
	  "Move       Left Right, Ctrl+B Ctrl+F, Ctrl+A (start), Ctrl+E (end)\n" \
	  "Delete     Backspace, Ctrl+D, Ctrl+K (to the end), Ctrl+U (to the start),\n" \
	  "           Ctrl+W (word), Ctrl+Y (paste what was cut)\n" \
	  "Complete   Tab completes commands, flags, paths and variables; a second\n" \
	  "           Tab lists the variants\n" \
	  "Suggest    Right or Ctrl+F accepts the grey history suggestion\n" \
	  "History    Up Down browse, Ctrl+R searches backwards, Ctrl+S forwards\n" \
	  "Other      Ctrl+L clears the screen, Ctrl+C drops the line, Ctrl+D on an\n" \
	  "           empty line leaves the shell", \
	  "editing - редактор строки\n" \
	  "\n" \
	  "Движение     Влево Вправо, Ctrl+B Ctrl+F, Ctrl+A (начало), Ctrl+E (конец)\n" \
	  "Удаление     Backspace, Ctrl+D, Ctrl+K (до конца), Ctrl+U (до начала),\n" \
	  "             Ctrl+W (слово), Ctrl+Y (вставить вырезанное)\n" \
	  "Дополнение   Tab дополняет команды, флаги, пути и переменные; второй Tab\n" \
	  "             показывает варианты\n" \
	  "Подсказка    Вправо или Ctrl+F принимает серую подсказку из истории\n" \
	  "История      Вверх Вниз - обзор, Ctrl+R - поиск назад, Ctrl+S - вперёд\n" \
	  "Прочее       Ctrl+L очищает экран, Ctrl+C сбрасывает строку, Ctrl+D на\n" \
	  "             пустой строке выходит из оболочки") \
	X(M_HP_FUNCTIONS, \
	  "functions - shell functions\n" \
	  "\n" \
	  "Define     name() { cmd; ... }   fn name() { ... }   fn name { ... }\n" \
	  "           function name { ... }\n" \
	  "Arguments  $1..$9 ${N} $# $* $@ \"$@\" inside the body, $0 is the name\n" \
	  "Control    return [CODE] leaves the function, local NAME[=V] declares a\n" \
	  "           function variable; calls may nest up to 200 levels\n" \
	  "Remove     unset -f NAME\n" \
	  "Keep       put the definition in the config file; it is loaded at start\n" \
	  "\n" \
	  "Example:\n" \
	  "  mkcd() { mkdir -p \"$1\" && cd \"$1\"; }", \
	  "functions - функции оболочки\n" \
	  "\n" \
	  "Определение  name() { cmd; ... }   fn name() { ... }   fn name { ... }\n" \
	  "             function name { ... }\n" \
	  "Аргументы    $1..$9 ${N} $# $* $@ \"$@\" в теле, $0 - имя функции\n" \
	  "Управление   return [КОД] выходит из функции, local ИМЯ[=З] объявляет\n" \
	  "             переменную функции; вложенность вызовов до 200\n" \
	  "Удаление     unset -f ИМЯ\n" \
	  "Сохранение   поместите определение в файл конфигурации; оно загружается\n" \
	  "             при запуске\n" \
	  "\n" \
	  "Пример:\n" \
	  "  mkcd() { mkdir -p \"$1\" && cd \"$1\"; }") \
	X(M_HP_RECOVERY, \
	  "recovery - explanations of errors and fast repeats\n" \
	  "\n" \
	  "When a command goes wrong in an interactive session Kryntal adds a short\n" \
	  "'hint:' line after the error. It never changes the command, its output\n" \
	  "or its exit status.\n" \
	  "\n" \
	  "  Typos        'gti' suggests git, 'cd..' suggests 'cd ..', 'Documents'\n" \
	  "               misspelled in a path suggests the closest existing name\n" \
	  "  Permissions  not executable files (chmod u+x), directories used as\n" \
	  "               commands, unreadable files, redirects into places you\n" \
	  "               cannot write\n" \
	  "  Paths        a missing directory (with mkdir -p), a file where a\n" \
	  "               directory is expected, links that loop\n" \
	  "  Builds       make, cmake, ninja, cc, cargo, npm, go and similar tools:\n" \
	  "               a missing project file, or the cause of a known error in\n" \
	  "               their output (missing header or library, undefined\n" \
	  "               reference, -Werror, no rule to make a target and others);\n" \
	  "               an unrecognised error is reported as undetermined\n" \
	  "  Crashes      segmentation faults, aborts and the out-of-memory killer\n" \
	  "\n" \
	  "To explain builds, the error output of build tools is also kept (the last\n" \
	  "16 KiB) while it is shown unchanged; compilers may then print without\n" \
	  "colours because their error output is not a terminal.\n" \
	  "\n" \
	  "After fixing the cause run 'retry': it shows the command and its context\n" \
	  "and asks [y/N] before repeating it in its directory (see: help retry).\n" \
	  "\n" \
	  "Settings: 'recovery = on | off' in the config file (default on) and\n" \
	  "'lang = en | ru' for the language of the hints. Hints appear only in\n" \
	  "interactive sessions, never in scripts, -c or piped input.\n" \
	  "\n" \
	  "Examples:\n" \
	  "  help retry\n" \
	  "  help config", \
	  "recovery - объяснение ошибок и быстрый повтор\n" \
	  "\n" \
	  "Когда команда в интерактивном сеансе завершается ошибкой, Kryntal\n" \
	  "добавляет после неё короткую строку 'подсказка:'. Она никогда не меняет\n" \
	  "команду, её вывод или код возврата.\n" \
	  "\n" \
	  "  Опечатки      'gti' предложит git, 'cd..' предложит 'cd ..', ошибка\n" \
	  "                в имени 'Documents' внутри пути предложит ближайшее\n" \
	  "                существующее имя\n" \
	  "  Права         неисполняемые файлы (chmod u+x), каталоги вместо команд,\n" \
	  "                нечитаемые файлы, перенаправление туда, куда вы не\n" \
	  "                можете писать\n" \
	  "  Пути          отсутствующий каталог (с mkdir -p), файл там, где нужен\n" \
	  "                каталог, зацикленные ссылки\n" \
	  "  Сборка        make, cmake, ninja, cc, cargo, npm, go и похожие\n" \
	  "                инструменты: отсутствующий файл проекта или причина\n" \
	  "                известной ошибки в их выводе (нет заголовка или\n" \
	  "                библиотеки, undefined reference, -Werror, нет правила\n" \
	  "                для цели и другие); нераспознанная ошибка помечается\n" \
	  "                как причина не определена\n" \
	  "  Падения       ошибки сегментации, аварийные завершения и убийца\n" \
	  "                по нехватке памяти\n" \
	  "\n" \
	  "Для объяснения сборок вывод ошибок сборочных инструментов также\n" \
	  "сохраняется (последние 16 КиБ), при этом показывается без изменений;\n" \
	  "компиляторы могут печатать без цветов, так как их вывод ошибок не\n" \
	  "является терминалом.\n" \
	  "\n" \
	  "Исправив причину, выполните 'retry': он покажет команду и её контекст\n" \
	  "и спросит [y/N] перед повтором в её каталоге (см.: help retry).\n" \
	  "\n" \
	  "Настройки: 'recovery = on | off' в файле конфигурации (по умолчанию on)\n" \
	  "и 'lang = en | ru' для языка подсказок. Подсказки появляются только\n" \
	  "в интерактивных сеансах, но не в скриптах, -c и конвейерном вводе.\n" \
	  "\n" \
	  "Примеры:\n" \
	  "  help retry\n" \
	  "  help config") \
	X(M_REC_PATH_ISFILE, \
	  "  hint: '{}' is a file, not a directory; to look at it use: cat {}", \
	  "  подсказка: '{}' - файл, а не каталог; чтобы посмотреть его, выполните: cat {}") \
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
	  "  KRYNTAL_THEMES  directory with the theme files\n" \
	  "  KRYNTAL_FLOWS   directory with the NAME.flow files\n" \
	  "  KRYNTAL_PROFILES directory with the NAME.profile files\n\n" \
	  "Default config file: ~/.config/kryntal/config\n" \
	  "Default history file: ~/.config/kryntal/history\n" \
	  "Default themes directory: ~/.config/kryntal/themes\n" \
	  "Default flows directory: ~/.config/kryntal/flows\n" \
	  "Default profiles directory: ~/.config/kryntal/profiles", \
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
	  "  KRYNTAL_THEMES  каталог с файлами тем\n" \
	  "  KRYNTAL_FLOWS   каталог с файлами ИМЯ.flow\n" \
	  "  KRYNTAL_PROFILES каталог с файлами ИМЯ.profile\n\n" \
	  "Файл конфигурации по умолчанию: ~/.config/kryntal/config\n" \
	  "Файл истории по умолчанию: ~/.config/kryntal/history\n" \
	  "Каталог тем по умолчанию: ~/.config/kryntal/themes\n" \
	  "Каталог сценариев по умолчанию: ~/.config/kryntal/flows\n" \
	  "Каталог профилей по умолчанию: ~/.config/kryntal/profiles")

#endif
