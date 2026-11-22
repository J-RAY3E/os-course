// ============================================================
// Отчёт по лабораторной работе «Командная оболочка»
// Вариант: proc-fork, shell-bg, FSIZE
// Перевод из LaTeX в Typst 0.15.1. Всё в оттенках серого.
// ============================================================

#set document(
  title: "Командная оболочка vtsh: fork, FSIZE и фоновые процессы",
  author: "Жан Карло Кантунья Саласар",
)

#set page(paper: "a4", margin: (left: 15mm, right: 15mm, top: 14mm, bottom: 13mm))
#set text(font: "Noto Serif", size: 10.5pt, lang: "ru")

// --- Код: без цветной подсветки, фон светло-серый ---
#set raw(theme: none)
#show raw: set text(font: "Noto Sans Mono")
#show raw.where(block: true): it => block(
  width: 100%,
  fill: luma(245),
  stroke: 0.5pt + luma(190),
  inset: (x: 7pt, y: 6pt),
  radius: 2pt,
  above: 3pt,
  below: 3pt,
)[
  #set text(size: 8pt, lang: "en")
  #align(left)[#it]
]

// --- Абзацы, списки, заголовки ---
#set par(first-line-indent: 0cm, justify: true, leading: 0.58em, spacing: 0.6em)
#set list(indent: 1.35em, body-indent: 0.55em, spacing: 0.22em)
#set heading(numbering: "1.1")
#show heading.where(level: 1): it => block(above: 14pt, below: 0pt)[
  #set text(size: 13pt, weight: "bold")
  #it
  #v(8pt)
]
#show heading.where(level: 2): it => block(above: 10pt, below: 0pt)[
  #set text(size: 11pt, weight: "bold")
  #it
  #v(8pt)
]

// --- Таблицы и подписи ---
#show table: set text(size: 8.5pt)
#show figure.caption: set text(size: 8.5pt)
#show figure.where(kind: "table"): set figure.caption(position: top)

// ============================================================
// Вспомогательные функции для рисунков (прямые и ортогональные линии)
// ============================================================
#let ARR = luma(30)    // цвет стрелок
#let BRD = luma(90)    // рамки блоков
#let FIL = luma(238)   // заливка обычного блока
#let FOP = luma(216)   // заливка блока-оператора

// Отрезок между произвольными точками (без стрелки)
#let seg(x1, y1, x2, y2, dashed: false, w: 0.9pt) = {
  let ox = calc.min(x1, x2)
  let oy = calc.min(y1, y2)
  place(top + left, dx: ox, dy: oy)[
    #line(
      start: (x1 - ox, y1 - oy),
      end: (x2 - ox, y2 - oy),
      stroke: (paint: ARR, thickness: w, dash: if dashed { "dashed" } else { none }),
    )
  ]
}

// Наконечники стрелок: остриё в точке (x, y)
#let headR(x, y) = place(top + left, dx: x - 6pt, dy: y - 3pt)[
  #polygon(fill: ARR, (0pt, 0pt), (6pt, 3pt), (0pt, 6pt))
]
#let headL(x, y) = place(top + left, dx: x, dy: y - 3pt)[
  #polygon(fill: ARR, (6pt, 0pt), (0pt, 3pt), (6pt, 6pt))
]
#let headD(x, y) = place(top + left, dx: x - 3pt, dy: y - 6pt)[
  #polygon(fill: ARR, (0pt, 0pt), (6pt, 0pt), (3pt, 6pt))
]

// Прямоугольный блок с центрированной подписью
#let bbox(x, y, w, h, label, fill: FIL, fs: 8pt, bold: false) = place(top + left, dx: x, dy: y)[
  #rect(width: w, height: h, fill: fill, stroke: 0.55pt + BRD, radius: 2pt)[
    #align(center + horizon)[
      #text(size: fs, weight: if bold { "bold" } else { "regular" })[#label]
    ]
  ]
]

// Точка в месте разветвления
#let dot(x, y) = place(top + left, dx: x - 1.6pt, dy: y - 1.6pt)[
  #circle(radius: 1.6pt, fill: ARR)
]

// Подпись, центрированная относительно заданной ширины
#let lbl(x, y, w, t, fs: 8pt, bold: false) = place(top + left, dx: x, dy: y)[
  #box(width: w)[#align(center)[#text(size: fs, weight: if bold { "bold" } else { "regular" })[#t]]]
]

// ============================================================
// Титульный лист (без колонтитулов)
// ============================================================
#set page(header: none, footer: none)

#v(1.1cm)
#align(center)[
  #text(size: 12pt, weight: "bold")[Федеральное государственное автономное образовательное учреждение высшего образования]
  #v(0.35em)
  #text(size: 12pt, weight: "bold")[«Санкт-Петербургский национальный исследовательский университет]
  #text(size: 12pt, weight: "bold")[информационных технологий, механики и оптики»]
  #v(0.5em)
  #text(size: 12pt, weight: "bold")[Факультет программной инженерии и компьютерной техники]
]

#v(3.1cm)
#align(center)[
  #text(size: 15pt, weight: "bold")[ОТЧЁТ]
  #v(0.5em)
  #text(size: 12pt)[по лабораторной работе № 1]
  #v(0.25em)
  #text(size: 12pt)[«Командная оболочка (shell)»]
  #v(0.25em)
  #text(size: 12pt)[Вариант: `proc-fork`, `shell-bg`, `FSIZE`]
]

#v(3.4cm)
#align(right)[
  #grid(
    columns: (auto, auto),
    column-gutter: 7pt,
    row-gutter: 3pt,
    [Выполнил:], [Жан Карло Кантунья Саласар],
    [Группа:], [P3320],
    [Преподаватель:], [Тюрин Иван Николаевич],
  )
]

#v(3.1cm)
#align(center)[Санкт-Петербург \ 2026]

#pagebreak()

// ============================================================
// Колонтитулы для основной части
// ============================================================
#set page(
  header: [
    #set text(size: 8pt, fill: luma(35))
    #grid(
      columns: (1fr, auto),
      [Лабораторная работа № 1 / Командная оболочка],
      context {
        let hs = query(heading.where(level: 1).before(here()))
        if hs.len() > 0 { hs.last().body } else { [] }
      },
    )
    #v(-3pt)
    #line(length: 100%, stroke: 0.4pt + luma(120))
  ],
  footer: [
    #align(center)[#context counter(page).display()]
  ],
)

#outline(title: [Содержание])
#pagebreak()

// ============================================================
= Введение и цель работы

#h(1.25cm) Цель работы — реализовать командную оболочку `vtsh` на языке C и разобрать, как она связывает командную строку с процессами операционной системы. Оболочка читает строку, выделяет команды и операторы, запускает внешние программы и сообщает результат их выполнения. Для создания и ожидания процессов используются системные интерфейсы `fork()`, `execv()` и `waitpid()`.

== Задание

#h(1.25cm) Вариант включает три обязательных пункта.

- *proc-fork* — дочерний процесс создаётся системным вызовом `fork()`.
- *shell-bg* — команда может выполняться в фоне оператором `&`.
- *FSIZE* — оболочка управляет мягким и жёстким пределом `RLIMIT_FSIZE` встроенной командой `ulimit -f`.

== Подход к реализации

#h(1.25cm) Обработка разделена на разбор строки, построение AST и исполнение его узлов. Такое устройство создаёт основу для расширения набора команд и операций через соответствующие модули, не перестраивая весь путь обработки. В качестве демонстрации реализованы операторы `;`, `&&`, `||`, встроенные команды `cd`, `ulimit`, `exit`, поиск внешних команд и вывод времени выполнения.

#h(1.25cm) Каталог, из которого запущена оболочка, принимается за её корень и отображается в приглашении как `~`. Команда `cd` разрешает переходы внутри этого каталога и запрещает выход за его границу. Оператор конвейера команд `|` и перенаправление ввода-вывода в вариант не входят.

// ============================================================
= Архитектура оболочки

== Модули

#h(1.25cm) Код разделён на модули с одной ответственностью. Таблица #ref(<tab:modules>, supplement: none) показывает, какой файл отвечает за разбор, исполнение, встроенные команды и фоновые задания. Такое разделение позволяет отдельно проверять разбор строки, построение дерева и запуск процессов.

#figure(
  table(
    columns: (108pt, 1fr),
    fill: (x, y) => if y == 0 { luma(235) } else { none },
    stroke: 0.4pt + luma(150),
    inset: 5pt,
    align: (left, left),
    table.header([Файл], [Назначение]),
    [`main.c`], [главный цикл: приглашение, чтение строки, вызов разбора и исполнения, обработка EOF],
    [`parser.c`], [поиск операторов, разбиение команды на аргументы, построение AST],
    [`resolver.c`], [обход AST, выбор пути программы, фоновые процессы, вызов исполнения и встроенных команд],
    [`builtins.c`, `builtins.h`], [`cd` с ограничением начального корня, `ulimit`, `exit`, состояние выхода и построение приглашения],
    [`execute.c`], [`fork()`, `execv()`, `waitpid()`, измерение времени, код возврата],
    [`process_manager.c`], [таблица фоновых заданий и обработчик `SIGCHLD`],
    [`test/*.py`], [автоматические тесты на unittest и CTest],
  ),
  caption: [Модули проекта `vtsh`],
  kind: "table",
  supplement: "Таблица",
) <tab:modules>

== Путь команды

#h(1.25cm) Рисунок #ref(<fig:pipeline>, supplement: none) показывает путь от введённой строки к выбору одного из трёх исполнителей: встроенной команды, внешней программы или фонового задания.

#figure(
  block(width: 490pt, height: 146pt, {
    bbox(0pt, 8pt, 70pt, 30pt, [строка \ `vtsh:~>`], fs: 7.6pt)
    bbox(95pt, 8pt, 90pt, 30pt, [`get_operators()` \ операторы], fs: 7.6pt)
    bbox(210pt, 8pt, 70pt, 30pt, [`getAst()` \ AST], fs: 8pt)
    bbox(310pt, 8pt, 95pt, 30pt, [`resolve_ast()`], fs: 8pt)

    seg(70pt, 23pt, 95pt, 23pt); headR(95pt, 23pt)
    seg(185pt, 23pt, 210pt, 23pt); headR(210pt, 23pt)
    seg(280pt, 23pt, 310pt, 23pt); headR(310pt, 23pt)

    seg(357.5pt, 38pt, 357.5pt, 64pt)
    seg(147.5pt, 64pt, 437.5pt, 64pt)
    dot(357.5pt, 64pt)

    bbox(100pt, 94pt, 95pt, 44pt, [`builtins.c` \ `cd`, `ulimit`, `exit`], fill: luma(248), fs: 7.4pt)
    bbox(255pt, 94pt, 125pt, 44pt, [внешняя команда \ `fork()` → `execv()` \ `waitpid()`], fs: 7.2pt)
    bbox(400pt, 94pt, 75pt, 44pt, [фон \ `OP_BACKGROUND`], fill: FOP, fs: 7.2pt)

    seg(147.5pt, 64pt, 147.5pt, 94pt); headD(147.5pt, 94pt)
    seg(317.5pt, 64pt, 317.5pt, 94pt); headD(317.5pt, 94pt)
    seg(437.5pt, 64pt, 437.5pt, 94pt); headD(437.5pt, 94pt)
  }),
  caption: [Этапы обработки команды и выбор исполнителя. Ветвление происходит после построения AST.],
  kind: "figure",
  supplement: "Рисунок",
) <fig:pipeline>

// ============================================================
= Синтаксический анализ

== Поиск операторов

#h(1.25cm) Разбор разделён на два этапа. Сначала `get_operators()` просматривает исходную строку и запоминает позиции операторов `;`, `&`, `&&`, `||` вне кавычек. Затем `getAst()` рекурсивно выбирает корневой оператор в диапазоне строки `[start, end)`, делит диапазон на левую и правую части и повторяет разбор. Базовый случай — один сегмент без операторов. Он разбивается на `argv` функцией `split()`, которая учитывает пробелы и снимает парные одинарные и двойные кавычки. Операторы внутри кавычек остаются частью аргумента. Экранирование обратной косой чертой и подстановка переменных в текущем варианте не реализованы. Поведение операторов списка команд соответствует описанию в руководстве Bash Reference Manual.

== Предшествование операторов и построение AST

#h(1.25cm) При построении AST оператор с более слабой связывающей силой помещается ближе к корню. При равной силе для `;` и `&` выбирается самый левый оператор, а для `&&` и `||` — самый правый, что сохраняет левую ассоциативность. Таблица #ref(<tab:prec>, supplement: none) показывает используемые значения и правило выбора корня.

#h(1.25cm) AST — бинарное дерево. Каждый узел хранит тип операции и указатели на левое и правое поддеревья; листья-команды содержат массив аргументов `argv`.

#figure(
  table(
    columns: (108pt, 1fr, 1fr),
    fill: (x, y) => if y == 0 { luma(235) } else { none },
    stroke: 0.4pt + luma(150),
    inset: 5pt,
    align: (left, left, left),
    table.header([Оператор], [Уровень предшествования], [Правило выбора корня]),
    [`;`, `&`], [3], [самый левый в диапазоне],
    [`&&`, `||`], [2], [самый правый при равенстве],
  ),
  caption: [Порядок связывания операторов в `vtsh`],
  kind: "table",
  supplement: "Таблица",
) <tab:prec>

== Пример разбора

#h(1.25cm) Для строки `echo hi && cd sub ; pwd` дерево имеет корень `;`. Левое поддерево — `&&`, правое — `pwd`. Порядок исполнения: `echo hi`, затем `cd sub`, затем `pwd`. Рисунок #ref(<fig:parse-stages>, supplement: none) показывает разбор как три последовательных этапа: поиск операторов, выбор корня и раскрытие поддеревьев. Стрелки на рисунке обозначают только структуру AST, а не порядок выполнения команд.

#figure(
  block(width: 470pt, height: 320pt, {
    // ---- этап 1 ----
    place(top + left, dx: 0pt, dy: 0pt)[
      #rect(width: 470pt, height: 62pt, fill: luma(249), stroke: 0.5pt + luma(190), radius: 3pt)
    ]
    place(top + left, dx: 8pt, dy: 4pt)[#text("1. Поиск операторов", size: 9.5pt, weight: "bold")]
    bbox(12pt, 28pt, 62pt, 24pt, [`echo hi`], fs: 7.8pt)
    bbox(80pt, 28pt, 32pt, 24pt, [`&&`], fill: FOP, fs: 8pt)
    bbox(118pt, 28pt, 58pt, 24pt, [`cd sub`], fs: 7.8pt)
    bbox(182pt, 28pt, 26pt, 24pt, [`;`], fill: FOP, fs: 8pt)
    bbox(214pt, 28pt, 44pt, 24pt, [`pwd`], fs: 7.8pt)
    lbl(270pt, 33pt, 190pt, [найдены `&&` и `;`], fs: 8.5pt)

    // ---- этап 2 ----
    place(top + left, dx: 0pt, dy: 70pt)[
      #rect(width: 470pt, height: 100pt, fill: luma(249), stroke: 0.5pt + luma(190), radius: 3pt)
    ]
    place(top + left, dx: 8pt, dy: 74pt)[#text("2. Выбор корня", size: 9.5pt, weight: "bold")]
    bbox(220pt, 94pt, 30pt, 24pt, [`;`], fill: FOP, fs: 8pt)
    bbox(132pt, 138pt, 36pt, 24pt, [`&&`], fill: FOP, fs: 8pt)
    bbox(295pt, 138pt, 50pt, 24pt, [`pwd`], fs: 7.8pt)
    seg(235pt, 118pt, 235pt, 128pt)
    seg(150pt, 128pt, 320pt, 128pt)
    dot(235pt, 128pt)
    seg(150pt, 128pt, 150pt, 138pt); headD(150pt, 138pt)
    seg(320pt, 128pt, 320pt, 138pt); headD(320pt, 138pt)
    lbl(365pt, 100pt, 100pt, [корень: `;`], fs: 8.5pt)

    // ---- этап 3 ----
    place(top + left, dx: 0pt, dy: 178pt)[
      #rect(width: 470pt, height: 142pt, fill: luma(249), stroke: 0.5pt + luma(190), radius: 3pt)
    ]
    place(top + left, dx: 8pt, dy: 182pt)[#text("3. Раскрытие поддеревьев", size: 9.5pt, weight: "bold")]
    bbox(220pt, 202pt, 30pt, 24pt, [`;`], fill: FOP, fs: 8pt)
    bbox(132pt, 246pt, 36pt, 24pt, [`&&`], fill: FOP, fs: 8pt)
    bbox(295pt, 246pt, 50pt, 24pt, [`pwd`], fs: 7.8pt)
    bbox(68pt, 288pt, 54pt, 24pt, [`echo hi`], fs: 7.6pt)
    bbox(180pt, 288pt, 50pt, 24pt, [`cd sub`], fs: 7.6pt)
    seg(235pt, 226pt, 235pt, 236pt)
    seg(150pt, 236pt, 320pt, 236pt)
    dot(235pt, 236pt)
    seg(150pt, 236pt, 150pt, 246pt); headD(150pt, 246pt)
    seg(320pt, 236pt, 320pt, 246pt); headD(320pt, 246pt)
    seg(150pt, 270pt, 150pt, 278pt)
    seg(95pt, 278pt, 205pt, 278pt)
    dot(150pt, 278pt)
    seg(95pt, 278pt, 95pt, 288pt); headD(95pt, 288pt)
    seg(205pt, 278pt, 205pt, 288pt); headD(205pt, 288pt)
    place(top + left, dx: 365pt, dy: 210pt)[
      #text(size: 8.5pt)[порядок выполнения: \ `echo hi`, `cd sub`, `pwd`]
    ]
  }),
  caption: [Этапы разбора строки `echo hi && cd sub ; pwd`. Сначала находятся операторы, затем выбирается корень `;`, после чего раскрываются поддеревья.],
  kind: "figure",
  supplement: "Рисунок",
) <fig:parse-stages>

// ============================================================
= Выполнение команд

== Встроенные команды

#h(1.25cm) Встроенные команды выполняются в процессе оболочки, чтобы их изменения сохранялись в самой оболочке. Внешняя команда запускается по найденному пути с её аргументами; этот выбор показан на рисунке #ref(<fig:builtin>, supplement: none).

#figure(
  block(width: 470pt, height: 185pt, {
    bbox(0pt, 18pt, 82pt, 30pt, [`OP_COMMAND`], fs: 7.8pt)
    bbox(112pt, 16pt, 110pt, 34pt, [имя встроенное?], fill: FOP, fs: 8pt)
    bbox(112pt, 92pt, 110pt, 34pt, [выполнить в оболочке \ изменить состояние], fill: luma(248), fs: 7.8pt)
    bbox(262pt, 18pt, 95pt, 30pt, [`resolve_path()`], fs: 7.6pt)
    bbox(272pt, 92pt, 75pt, 28pt, [`fork()`], fs: 8pt)
    bbox(205pt, 152pt, 105pt, 28pt, [ребёнок: `execv()`], fs: 7.6pt)
    bbox(345pt, 152pt, 115pt, 28pt, [родитель: `waitpid()`], fs: 7.6pt)
    bbox(392pt, 18pt, 74pt, 30pt, [не найдено \ `127`], fs: 7.8pt)

    seg(82pt, 33pt, 112pt, 33pt); headR(112pt, 33pt)
    seg(167pt, 50pt, 167pt, 92pt); headD(167pt, 92pt)
    lbl(138pt, 66pt, 28pt, [да], fs: 8pt)
    seg(222pt, 33pt, 262pt, 33pt); headR(262pt, 33pt)
    lbl(231pt, 20pt, 28pt, [нет], fs: 8pt)
    seg(357pt, 33pt, 392pt, 33pt); headR(392pt, 33pt)
    seg(309.5pt, 48pt, 309.5pt, 92pt); headD(309.5pt, 92pt)
    seg(309.5pt, 120pt, 309.5pt, 136pt)
    seg(257.5pt, 136pt, 402.5pt, 136pt)
    dot(309.5pt, 136pt)
    seg(257.5pt, 136pt, 257.5pt, 152pt); headD(257.5pt, 152pt)
    seg(402.5pt, 136pt, 402.5pt, 152pt); headD(402.5pt, 152pt)
  }),
  caption: [Выбор между встроенной и внешней командой. Встроенная команда не создаёт процесс; внешняя проходит через `fork()`, `execv()` и `waitpid()`.],
  kind: "figure",
  supplement: "Рисунок",
) <fig:builtin>

== Внешние команды и время

#h(1.25cm) Для внешней команды оболочка передаёт путь к программе и её аргументы исполнителю. Листинг #ref(<lst:exec>, supplement: none) показывает запуск процесса и ожидание его завершения.

#figure(
  ```c
  int execute_command(const char *command, char *const argv[]) {
      if (!command || !argv || !argv[0]) return -1;
      struct timespec start, end;
      long s = get_time(&start);

      pid_t pid = fork();
      if (pid < 0) { perror("fork"); return -1; }
      if (pid == 0) {
          signal(SIGINT, SIG_DFL);      /* Ctrl+C must terminate the command */
          execv(command, argv);
          perror("execv");
          _exit(127);
      }

      int status = wait_for(pid);
      long e = get_time(&end);
      fprintf(stderr, "Time: %.3f ms\n", (e - s) / 1e6);
      return status;
  }
  ```,
  caption: [Запуск внешней команды и измерение времени. Модуль `execute.c`],
  kind: "listing",
  supplement: "Листинг",
) <lst:exec>

#h(1.25cm) Время измеряется через `CLOCK_MONOTONIC`: эти часы не изменяются при корректировке системного времени. Результат `waitpid()` декодируется: обычный выход даёт `WEXITSTATUS`, а завершение сигналом преобразуется в `128 + WTERMSIG`, чтобы представить сигнал как отдельный код завершения в соглашении оболочки. Время и сообщения об ошибках направляются в `stderr`, отдельно от вывода команды.

== Ограничение `cd` и приглашение

#h(1.25cm) При старте `builtins_init()` вызывает `getcwd()` и запоминает канонический текущий каталог как корень оболочки. Команда `cd` строит абсолютный путь, вызывает `realpath()` и проверяет, что результат равен корню или лежит внутри него с учётом границы каталога. Разрешены `cd`, `cd ~`, `cd ~/sub` и относительные пути вниз. Запрещены `cd ..` из корня, абсолютные пути вне корня и симлинки, ведущие наружу. Ограничение путевое, а не sandbox: между `realpath()` и `chdir()` остаётся теоретическая гонка.

#h(1.25cm) Приглашение вычисляется по тому же корню. В корне печатается `vtsh:~>`, во вложенном каталоге — `vtsh:~/sub>`. Для неинтерактивного ввода из pipe печатается прежнее `vtsh>`, поэтому формат вывода тестов не меняется. Рисунок #ref(<fig:timeline>, supplement: none) показывает пример последовательности `echo hi ; cd sub ; pwd`: внешние команды создают процессы, а `cd` выполняется внутри оболочки.

#figure(
  block(width: 470pt, height: 200pt, {
    // линии времени
    seg(60pt, 26pt, 60pt, 196pt, dashed: true, w: 0.6pt)
    seg(240pt, 26pt, 240pt, 196pt, dashed: true, w: 0.6pt)
    seg(420pt, 26pt, 420pt, 196pt, dashed: true, w: 0.6pt)

    lbl(20pt, 5pt, 80pt, [оболочка], fs: 9pt, bold: true)
    lbl(185pt, 5pt, 110pt, [дочерний процесс], fs: 9pt, bold: true)
    lbl(380pt, 5pt, 80pt, [ядро / файл], fs: 9pt, bold: true)

    // echo hi
    place(top + left, dx: 2pt, dy: 42pt)[#text(size: 8pt)[`echo hi`]]
    seg(60pt, 48pt, 240pt, 48pt); headR(240pt, 48pt)
    lbl(118pt, 36pt, 65pt, [`fork()`], fs: 8pt)
    seg(240pt, 48pt, 420pt, 48pt); headR(420pt, 48pt)
    lbl(310pt, 36pt, 65pt, [`execv()`], fs: 8pt)
    seg(240pt, 64pt, 60pt, 64pt, dashed: true); headL(60pt, 64pt)
    lbl(118pt, 69pt, 65pt, [`waitpid()`], fs: 8pt)

    // cd sub
    place(top + left, dx: 2pt, dy: 104pt)[#text(size: 8pt)[`cd sub`]]
    seg(60pt, 110pt, 420pt, 110pt); headR(420pt, 110pt)
    lbl(215pt, 98pt, 65pt, [`chdir()`], fs: 8pt)

    // pwd
    place(top + left, dx: 2pt, dy: 144pt)[#text(size: 8pt)[`pwd`]]
    seg(60pt, 150pt, 240pt, 150pt); headR(240pt, 150pt)
    lbl(118pt, 138pt, 65pt, [`fork()`], fs: 8pt)
    seg(240pt, 150pt, 420pt, 150pt); headR(420pt, 150pt)
    lbl(310pt, 138pt, 65pt, [`execv()`], fs: 8pt)
    seg(240pt, 166pt, 60pt, 166pt, dashed: true); headL(60pt, 166pt)
    lbl(118pt, 171pt, 65pt, [`waitpid()`], fs: 8pt)
  }),
  caption: [Временная диаграмма для `echo hi ; cd sub ; pwd`. `cd` не создаёт процесс; остальные команды используют `fork()`, `execv()` и `waitpid()`.],
  kind: "figure",
  supplement: "Рисунок",
) <fig:timeline>

// ============================================================
= Операторы и фоновые процессы

== Условные и последовательные операторы

#h(1.25cm) Оператор `;` выполняет обе части по очереди. Оператор `&&` выполняет правую часть только при успехе левой. Оператор `||` выполняет правую часть только при ошибке левой. Таблица #ref(<tab:ops>, supplement: none) сводит правила вместе.

#figure(
  table(
    columns: (58pt, 1fr, 1fr),
    fill: (x, y) => if y == 0 { luma(235) } else { none },
    stroke: 0.4pt + luma(150),
    inset: 5pt,
    align: (left, left, left),
    table.header([Оператор], [Когда выполняется правая часть], [Возвращаемый статус]),
    [`;`], [всегда], [статус правой части],
    [`&&`], [левая часть завершилась успешно], [статус правой; иначе статус левой],
    [`||`], [левая часть завершилась с ошибкой], [статус правой; иначе статус левой],
    [`&`], [сразу, в отдельном процессе-обёртке], [`0` в родителе],
  ),
  caption: [Правила выполнения операторов],
  kind: "table",
  supplement: "Таблица",
) <tab:ops>

#h(1.25cm) Для `&` создаётся процесс-обёртка: он выполняет всё поддерево, а родитель сразу возвращает управление и регистрирует pid. Поэтому `a && b &` запускает в фоне всю цепочку, а не только `a`.

== Фоновые процессы

#h(1.25cm) При `OP_BACKGROUND` оболочка создаёт процесс-обёртку, который разрешает всё левое поддерево. Родитель не ждёт его завершения и возвращает `0`, если запуск удался; этот код означает успешный запуск задания, а не итоговый статус его команды. Внутри обёртки внешние команды выполняются обычным путём: обёртка создаёт процесс программы и ждёт его. Поэтому ожидание команды происходит внутри фонового задания, а основной процесс оболочки сразу возвращается к приглашению.

#h(1.25cm) Родитель блокирует `SIGCHLD` до `fork()` и регистрации PID обёртки, чтобы обработчик не успел проверить ещё не зарегистрированный PID. После регистрации маска восстанавливается; если ребёнок уже завершился, ожидающий сигнал запускает обработчик. В ребёнке обработчик `SIGCHLD` сбрасывается в значение по умолчанию, чтобы он не забирал статусы команд, которые обёртка ожидает сама. Листинг #ref(<lst:bg>, supplement: none) показывает эту последовательность.

#figure(
  ```c
  case OP_BACKGROUND: {
      sigset_t block, old;
      sigemptyset(&block);
      sigaddset(&block, SIGCHLD);
      sigprocmask(SIG_BLOCK, &block, &old);
      pid_t pid = fork();
      if (pid < 0) { sigprocmask(SIG_SETMASK, &old, NULL);
                     perror("fork"); return -1; }
      if (pid == 0) {
          sigprocmask(SIG_SETMASK, &old, NULL);
          signal(SIGCHLD, SIG_DFL);   /* wrapper waits for its own children */
          int st = resolve_ast(root->left);
          _exit(st);
      }
      job_register(pid);              /* register before unblocking */
      sigprocmask(SIG_SETMASK, &old, NULL);
      return 0;
  }
  ```,
  caption: [Фоновая ветка с блокировкой `SIGCHLD`. Модуль `resolver.c`],
  kind: "listing",
  supplement: "Листинг",
) <lst:bg>

#h(1.25cm) Дочерний процесс разрешает левое поддерево и завершается через `_exit(st)`, чтобы не выполнять повторно обработчики завершения и не сбрасывать скопированные буферы stdio. Родитель возвращает управление после успешного запуска задания, не ожидая его итогового статуса.

#h(1.25cm) Таблица заданий содержит 64 записи. После завершения обёртки обработчик забирает её статус и освобождает запись. Если все слоты заняты, текущая реализация не регистрирует новый PID; поэтому при заполненной таблице очистка нового фонового процесса не гарантируется.

// ============================================================
= Ограничение размера файла

== Лимит `RLIMIT_FSIZE`

#h(1.25cm) Лимит `RLIMIT_FSIZE` ограничивает максимальный размер создаваемого или расширяемого файла. В структуре `struct rlimit` поле `rlim_cur` содержит мягкий предел, а поле `rlim_max` задаёт жёсткую верхнюю границу для него. Оба значения наследуются дочерними процессами при вызовах `fork()` и `exec()`. Непривилегированный процесс может уменьшить жёсткий предел, но не может увеличить его обратно.

== Команда `ulimit`

#h(1.25cm) Встроенная команда `ulimit` поддерживает режимы из таблицы #ref(<tab:ulimit>, supplement: none). Значение задаётся целым числом; дробные значения и суффиксы не поддерживаются. Флаги можно объединять, например `-Sf`. В `vtsh` числовое значение задаётся в байтах и напрямую передаётся в `setrlimit()`; например, `ulimit -Sf 100` устанавливает предел размера файла в 100 байт.

#figure(
  table(
    columns: (150pt, 1fr),
    fill: (x, y) => if y == 0 { luma(235) } else { none },
    stroke: 0.4pt + luma(150),
    inset: 5pt,
    align: (left, left),
    table.header([Команда], [Действие]),
    [`ulimit`, `ulimit -f`], [показать мягкий и жёсткий пределы],
    [`ulimit -Sf N`], [изменить только мягкий предел],
    [`ulimit -Hf N`], [изменить только жёсткий предел],
    [`ulimit -f N`], [изменить оба предела, если не указаны `-S` и `-H`],
    [`ulimit -f unlimited`], [установить `RLIM_INFINITY`],
  ),
  caption: [Режимы команды `ulimit`],
  kind: "table",
  supplement: "Таблица",
) <tab:ulimit>

#h(1.25cm) Листинг #ref(<lst:ulimit>, supplement: none) показывает разбор значения и установку лимита через `setrlimit()`.

#figure(
  ```c
  if (strcmp(val, "unlimited") == 0) {
      v = RLIM_INFINITY;
  } else {
      char *end;
      errno = 0;
      unsigned long long x = strtoull(val, &end, 10);
      if (val[0] == '-' || val[0] == '\0' || *end != '\0' || errno) {
          fprintf(stderr, "ulimit: %s: invalid number\n", val);
          return 1;
      }
      v = x;
  }

  if (!do_soft && !do_hard) do_soft = do_hard = 1;
  if (do_soft) rl.rlim_cur = v;
  if (do_hard) rl.rlim_max = v;
  if (rl.rlim_cur != RLIM_INFINITY && rl.rlim_max != RLIM_INFINITY &&
      rl.rlim_cur > rl.rlim_max) {
      fprintf(stderr, "ulimit: soft limit cannot exceed hard limit\n");
      return 1;
  }
  if (setrlimit(RLIMIT_FSIZE, &rl) < 0) { perror("ulimit: setrlimit"); return 1; }
  ```,
  caption: [Разбор значения и установка лимита. Модуль `builtins.c`],
  kind: "listing",
  supplement: "Листинг",
) <lst:ulimit>

== Сигнал `SIGXFSZ`

#h(1.25cm) `SIGXFSZ` приходит при попытке превысить `RLIMIT_FSIZE`; стандартное действие завершает процесс. Если сигнал перехвачен, операция ввода-вывода может вернуть `EFBIG`. В Linux сигнал имеет номер 25, поэтому оболочка показывает код `153`. Проверка описана в разделе #ref(<sec:verification>, supplement: none).

// ============================================================
= Сигналы

== Таблица сигналов

#h(1.25cm) В оболочке используются три сигнала. Таблица #ref(<tab:signals>, supplement: none) показывает, кто отправляет сигнал, зачем он нужен и как оболочка его обрабатывает. Важно различать процесс, который получает сигнал, и процесс, который устанавливает обработчик.

#figure(
  table(
    columns: (64pt, 58pt, 1fr, 1fr),
    fill: (x, y) => if y == 0 { luma(235) } else { none },
    stroke: 0.4pt + luma(150),
    inset: 5pt,
    align: (left, left, left, left),
    table.header([Сигнал], [Источник], [Назначение], [Обработка в `vtsh`]),
    [`SIGINT`], [терминал], [прервать текущую команду],
      [оболочка игнорирует; дочерний процесс получает `SIG_DFL`],
    [`SIGCHLD`], [ядро], [сообщить о завершении ребёнка],
      [обработчик `take_children_processes()`; `waitpid(..., WNOHANG)`; освобождение слота],
    [`SIGXFSZ`], [ядро], [сообщить о превышении `RLIMIT_FSIZE`],
      [действие по умолчанию; процесс завершается, оболочка получает код 153],
  ),
  caption: [Сигналы в `vtsh`],
  kind: "table",
  supplement: "Таблица",
) <tab:signals>

== Сигнал `SIGINT`

#h(1.25cm) При запуске оболочка в `main.c` задаёт для `SIGINT` действие `SIG_IGN`, чтобы нажатие Ctrl+C не завершало саму оболочку. Дочерний процесс перед `execv()` восстанавливает действие по умолчанию `SIG_DFL`, поэтому сигнал может завершить внешнюю команду. Это нужно, поскольку ребёнок наследует настройки сигналов родителя, а игнорируемое действие сохраняется и после `execv()`.

#h(1.25cm) В том же `main.c` обработчик `SIGCHLD` устанавливается вызовом `sigaction()`. Поле `sa_handler` указывает на функцию `take_children_processes()`, а `sa_flags` задаёт дополнительные правила её вызова. Флаг `SA_RESTART` просит возобновлять системные вызовы, прерванные сигналом, если этот вызов поддерживает перезапуск. `SA_NOCLDSTOP` отключает уведомления `SIGCHLD` об остановке или продолжении дочернего процесса, оставляя уведомления о его завершении. Обработчик не вызывает `printf()`, `malloc()` и другие функции, не предназначенные для вызова из обработчика сигналов.

== `SIGCHLD` и зомби-процессы

#h(1.25cm) Завершившийся процесс находится в состоянии `Z`, пока родитель не заберёт статус через `wait()` или `waitpid()`; ядро хранит его PID и код завершения. Для переднего плана статус забирается синхронно вызовом `waitpid()`. Для фона обработчик `SIGCHLD` проверяет PID с `WNOHANG` и собирает статус только завершившихся процессов, освобождая слот. Он сохраняет `errno` и не вызывает `printf()` или `malloc()`. Блокировка вокруг `fork()` и `job_register()` устраняет гонку с регистрацией PID.

#h(1.25cm) Для проверки после завершения задания используется `ps -o pid,ppid,stat,cmd`; у завершённых фоновых процессов не должно оставаться состояния `Z`. При заполнении таблицы на 64 задания гарантия не распространяется на следующий незарегистрированный процесс.

// ============================================================
= Тестирование <sec:verification>

== Сборка и запуск

#h(1.25cm) Сборка и автоматические проверки запускаются командами CMake и CTest:

#figure(
  ```bash
  cmake -S . -B build
  cmake --build build
  ctest --test-dir build --output-on-failure
  ```,
  caption: [Сборка и запуск тестов],
  kind: "listing",
  supplement: "Листинг",
) <lst:build>

#h(1.25cm) CTest запускает Python-тесты и дополнительные проверки операторов, кавычек и лимитов `RLIMIT_FSIZE`. Проверка повышения жёсткого лимита пропускается при запуске от root. Итог последнего прогона приведён в Листинге #ref(<lst:ctest-result>, supplement: none).

#figure(
  ```bash
  100% tests passed, 0 tests failed out of 1
  ```,
  caption: [Результат CTest],
  kind: "listing",
  supplement: "Листинг",
) <lst:ctest-result>

== Ручная проверка варианта

#h(1.25cm) Листинг #ref(<lst:manual-background>, supplement: none) показывает сеанс в псевдотерминале: `sleep` в фоне, `echo`, ожидание командой `sleep 0.25` и проверка детей. Строка `Time: 101.691 ms` относится к завершившемуся фоновому `sleep`. Число `5` — PID `vtsh` от `subprocess.Popen.pid`.

#figure(
  ```bash
  vtsh:~> sleep 0.1 &
  vtsh:~> echo ok
  ok
  Time: 1.483 ms
  vtsh:~> sleep 0.25
  Time: 101.691 ms
  Time: 251.434 ms
  vtsh:~> ps -o pid,ppid,stat,cmd --ppid 5
      PID    PPID STAT CMD
       10       5 R    ps -o pid,ppid,stat,cmd --ppid 5
  Time: 5.062 ms
  ```,
  caption: [Фоновый запуск и проверка сбора процесса],
  kind: "listing",
  supplement: "Листинг",
) <lst:manual-background>

#h(1.25cm) После завершения фонового задания в состоянии `R` остался только `ps`, зомби нет. В отдельной сессии лимит `RLIMIT_FSIZE` установлен в 100 байт и прочитан обратно, Листинг #ref(<lst:manual-soft>, supplement: none).

#figure(
  ```bash
  vtsh:~> ulimit -Sf 100
  vtsh:~> ulimit -Sf
  soft limit: 100
  ```,
  caption: [Установка и чтение мягкого лимита],
  kind: "listing",
  supplement: "Листинг",
) <lst:manual-soft>

#h(1.25cm) Проверка жёсткого предела в Листинге #ref(<lst:manual-hard>, supplement: none) выполнена в одноразовой сессии. Сначала мягкий предел снижен до 100 байт, затем жёсткий предел установлен на 200 байт. Попытка поднять оба предела до 300 завершается ошибкой; повторное чтение подтверждает, что жёсткий предел остался 200.

#figure(
  ```bash
  vtsh:~> ulimit -Sf 100
  vtsh:~> ulimit -Hf 200
  vtsh:~> ulimit -f 300
  ulimit: setrlimit: Operation not permitted
  vtsh:~> ulimit -Sf
  soft limit: 100
  vtsh:~> ulimit -Hf
  hard limit: 200
  vtsh:~>
  ```,
  caption: [Жёсткий предел нельзя повысить без привилегий],
  kind: "listing",
  supplement: "Листинг",
) <lst:manual-hard>

#h(1.25cm) Листинг #ref(<lst:manual-fsize>, supplement: none) показывает, что дочерняя команда `dd` унаследовала мягкий предел и записала ровно 100 байт из 200 запрошенных. Для фиксации кода сигнала временная библиотека `LD_PRELOAD` оборачивала `waitpid()`. При `WIFSIGNALED(*status)` она печатала `WTERMSIG(*status)` и `128 + WTERMSIG(*status)`; эта временная библиотека не входит в проект. Обычный интерфейс `vtsh` код команды не печатает.

#figure(
  ```bash
  vtsh:~> ulimit -Sf 100
  vtsh:~> dd if=/dev/zero of=/tmp/vtsh-report-fsize.bin bs=1 count=200 status=none
  [waitpid probe] signal=25 mapped=153
  Time: 126.195 ms
  vtsh:~>
  $ stat -c %s /tmp/vtsh-report-fsize.bin
  100
  ```,
  caption: [Наследование лимита и результат диагностического probe],
  kind: "listing",
  supplement: "Листинг",
) <lst:manual-fsize>

// ============================================================
= Заключение

#h(1.25cm) В результате работы была разработана оболочка `vtsh`, которая позволяет разбирать команды, формировать AST и запускать внешние программы. Реализованная поддержка фонового выполнения позволяет продолжать работу с оболочкой, не дожидаясь завершения запущенных процессов. При этом оболочка отслеживает их завершение и освобождает связанные с ними ресурсы. Также реализована встроенная команда `ulimit`, с помощью которой можно задавать ограничение `RLIMIT_FSIZE`. Оно наследуется дочерними процессами и определяет максимальный размер создаваемых ими файлов.

#h(1.25cm) Таким образом, реализованы основные возможности, предусмотренные вариантами `proc-fork`, `shell-bg` и `FSIZE`. При этом текущая версия остаётся базовой: перенаправления ввода-вывода, конвейеры и полноценное управление заданиями пока не реализованы, а количество одновременно отслеживаемых фоновых процессов ограничено 64.

= Список литературы

#set enum(numbering: "1.", body-indent: 1.2em, spacing: 0.25em)
#set text(size: 9pt)
+ Kerrisk, M. *fork(2)* — Linux manual page. \
  URL: https://man7.org/linux/man-pages/man2/fork.2.html
+ Kerrisk, M. *execve(2)* — Linux manual page. \
  URL: https://man7.org/linux/man-pages/man2/execve.2.html
+ Kerrisk, M. *wait(2)* — Linux manual page. \
  URL: https://man7.org/linux/man-pages/man2/waitpid.2.html
+ Kerrisk, M. *getrlimit(2)* — Linux manual page. \
  URL: https://man7.org/linux/man-pages/man2/getrlimit.2.html
+ Kerrisk, M. *write(2)* — Linux manual page. \
  URL: https://man7.org/linux/man-pages/man2/write.2.html
+ Kerrisk, M. *signal(7)* — Linux manual page. \
  URL: https://man7.org/linux/man-pages/man7/signal.7.html
+ Kerrisk, M. *sigaction(2)* — Linux manual page. \
  URL: https://man7.org/linux/man-pages/man2/sigaction.2.html
+ Kerrisk, M. *signal-safety(7)* — Linux manual page. \
  URL: https://man7.org/linux/man-pages/man7/signal-safety.7.html
+ GNU Project. *Bash Reference Manual: Lists*. \
  URL: https://www.gnu.org/software/bash/manual/html_node/Lists.html
+ Материалы курса «Операционные системы». Санкт-Петербург: ИТМО, 2026.
