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
	X(M_HELP_ECHO, "  echo [-n] [ARGS]    print the arguments", \
	  "  echo [-n] [ARGS]    вывести аргументы") \
	X(M_HELP_LANG, "  lang [en|ru]        show or switch the interface language", \
	  "  lang [en|ru]        показать или сменить язык интерфейса") \
	X(M_HELP_CONFIG, "  config              show the active configuration", \
	  "  config              показать действующую конфигурацию") \
	X(M_HELP_VERSION, "  version             print the version", \
	  "  version             показать версию") \
	X(M_HELP_TAIL, "Any other command is started as an external program.", \
	  "Любая другая команда запускается как внешняя программа.") \
	X(M_HELP_SYNTAX, \
	  "Syntax: 'text' \"text\" \\c $VAR ${VAR} $? | && || ; < > >> 2> 2>&1", \
	  "Синтаксис: 'текст' \"текст\" \\c $VAR ${VAR} $? | && || ; < > >> 2> 2>&1") \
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
	X(M_CFG_PATH, "Config file: {}", "Файл конфигурации: {}") \
	X(M_CFG_MISSING, "Config file not found, defaults are used.", \
	  "Файл конфигурации не найден, используются значения по умолчанию.") \
	X(M_CFG_LANG, "lang = {}", "lang = {}") \
	X(M_CFG_SRC, "Language source: {}", "Источник языка: {}") \
	X(M_CFG_PROMPT, "prompt = {}", "prompt = {}") \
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
	X(M_WARN_ENV_LANG, "kryntal: KRYNTAL_LANG: unsupported value '{}', ignored", \
	  "kryntal: KRYNTAL_LANG: неподдерживаемое значение '{}', пропущено") \
	X(M_USAGE, \
	  "Usage: kryntal [OPTIONS]\n\n" \
	  "Options:\n" \
	  "  -c COMMAND      run COMMAND and exit\n" \
	  "  --lang LANG     interface language: en or ru\n" \
	  "  -V, --version   print the version and exit\n" \
	  "  -h, --help      show this help and exit\n\n" \
	  "Environment:\n" \
	  "  KRYNTAL_LANG    interface language: en or ru\n" \
	  "  KRYNTAL_CONFIG  path of the config file\n\n" \
	  "Default config file: ~/.config/kryntal/config", \
	  "Использование: kryntal [ПАРАМЕТРЫ]\n\n" \
	  "Параметры:\n" \
	  "  -c КОМАНДА      выполнить КОМАНДУ и выйти\n" \
	  "  --lang ЯЗЫК     язык интерфейса: en или ru\n" \
	  "  -V, --version   показать версию и выйти\n" \
	  "  -h, --help      показать эту справку и выйти\n\n" \
	  "Окружение:\n" \
	  "  KRYNTAL_LANG    язык интерфейса: en или ru\n" \
	  "  KRYNTAL_CONFIG  путь к файлу конфигурации\n\n" \
	  "Файл конфигурации по умолчанию: ~/.config/kryntal/config")

#endif
