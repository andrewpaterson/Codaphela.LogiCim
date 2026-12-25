# LogiCim

A digital logic simulator: the C++ version of Logicim, with an IntelliJ-style interface on CommonLibraries'
WindowLib, and KiCad import.  It needs CommonLibraries checked out beside it (`../CommonLibraries`).

## Layout

- Design pages: `Libraries/LogicimLib/Docs/logicim` (`index.md`, `design.md`: LogicimLib and KicadImporterLib,
  `app.md`: the application, its navigation and the WindowLib port's gaps); the website gathers them.  Read them
  before changing what they cover.
- A design page's main classes name it in their headers, one line above the class, `//Design page: Docs/...`
  (`DocsPlan.txt` G1); a new design page adds it to its own.
- A page names a file of its own folder, the one its `Docs` folder is in, by its path in that folder: on
  ProceduralLib's pages [`SolidFlat.h`] and `TexturePlan.txt`, never [`ProceduralLib/SolidFlat.h`].  The site build
  fails on a reference that names a file of the page's own folder with more than that, and a name that files in
  several folders end with is the page's own folder's.
- A class's description, `Name.md` beside `Name.h` (a `##` section a class, a `###` section a member), is made into
  its class page on the website; `../HCP65/Website/DocsPlan.txt` J8 is their standard, and only the classes the user
  names as stable are described.  Before writing or changing a member's description, read its body, then ask the index
  for the uses of what it touches, the fields it writes and the members it calls or is called by (`hcp65index -usages
  <members> <solution.sln>`; `../HCP65-IDE/HCP65IDE/HCP65IDE/Docs/ide/analysis.md`, "Finding what a member's
  description depends on"), and read those bodies too, as far as the effect the text will describe.  Each verb says
  what the member's own body does (sets, adds, returns, frees); an effect elsewhere is named as the code that has it
  ("CMaps::Blit draws it").  A claim the code doesn't settle is marked as unsettled, not written as fact.  Write each
  section as sentences a reader new to the class can follow: a function's starts with a verb saying what its body does
  ("Initialises the map and marks it active", never "The map, active"), though one that only answers a question may
  start with what it returns ("Whether ...", "How many ..."), and no section leaves its reader to work out what a word
  stands for from another section (J9).
- A design page is written as a class's description is (J9): plain sentences a reader new to its subject can follow,
  each verb saying what the code it names does, and a claim the code doesn't settle marked as unsettled.  Its
  paragraphs are short, one idea each and at most about eight lines; things alike (modifiers, checks, cases) go in a
  list, and a subject with several ideas gets a heading of its own.
  It has no Decisions section: a decision is said where its subject is, as what the code does and why (the user:
  "it reads really strangely", 2026-12-20).  Nor does it say who chose what or when ("I asked for", "my ruling",
  "the user's choice", "(decided 2026-12-04)"); something chosen but not yet confirmed is listed in Not done.
- `LogiCim/`: the app (`LogiCim.sln`) and its checks (`Checks/LogicimChecks.py`; the `LOGICIM_*` variables are in
  `app.md`).
- `Libraries/LogicimLib`: the interface and views (gates, ports, traces, the circuit view) on SupportLib's
  CGeometryMap.  `Libraries/KicadImporterLib`: reads KiCad schematics into circuits.
- `Tests/TestLogicimLib`, `Tests/TestKicadImporterLib`.
- The simulation itself (timeline, voltages, traces, ports, ICs, gates) is CommonLibraries'
  MicroprocessorLib, which depends on BaseLib and StandardLib only: interface code belongs here, not there.

## Building and testing

- `cmake -S LogiCim -B ../build/LogiCimRelease -DCMAKE_BUILD_TYPE=Release`, then `cmake --build`.
- On Windows the `run-logicim` skill (`.claude/skills/run-logicim`) builds it with MSBuild and drives the
  window: placing components, drawing wires, screenshots.
- Tests build with CMake as in CommonLibraries (`cmake -S Tests/TestLogicimLib -B ../build/TestLogicimLib64
  -DBASELIB_64=ON`, then `cmake --build` and `ctest --test-dir`).

## Rules

- Before searching the text for where a C++ symbol is defined, what uses, calls or overrides it, a class's bases and
  derived classes, or the pages that name it, ask the running IDE's index with the `hcp65` tools (`find_symbol`,
  `find_definition`, `find_usages`, `find_pages`, `find_hierarchy`, `find_callers`;
  `../HCP65-IDE/HCP65IDE/HCP65IDE/Docs/ide/claude-tab.md`, "Asking the index").  It has unsaved edits, and tells one
  class's `Init` from another's.  A search is still right for what isn't a name: comments, strings, build files,
  assembly, code an `#if` leaves out.  With no IDE open on the code, or no such tools in the session, run `hcp65index
  -usages` or search.
- Before declaring a class or struct that holds other things (a list, a pool, a cache, a buffer kept) or hands out
  memory, look for one that exists: read the facilities page
  (`../CommonLibraries/Libraries/BaseLib/Docs/libraries/facilities.md`) and Collection Choice
  (`baselib/choosing.md` beside it), and run `hcp65index -classes <words> [-holds pointer,count,self] <solution.sln>`
  (HCP65-IDE's `hcp65index`; `../HCP65-IDE/HCP65IDE/HCP65IDE/Docs/ide/analysis.md`, "Finding a class that already
  exists").  If a new one is written all the same, its commit message says what was looked for and why what was found
  wouldn't do (CommonLibraries' `ExistingFacilitiesPlan.txt` step 3).
- Each commit starts the Analyse command's run over its lines in the background (a post-commit hook, put in with
  `python3 ../CommonLibraries/analysis_hook.py install`; CommonLibraries' `ExistingFacilitiesPlan.txt` step 5).  The
  next commit prints what each run finished since found; `../CommonLibraries/analysis_hook.py status` lists the runs
  and `show [<commit>]` prints one.  Answer a run's findings before committing again: change the code, or keep a
  finding out with `//noinspection <Check>: <reason>` on the line above it.  `ANALYSIS_HOOK=0` skips the run (a
  rebase, a series of mechanical commits).
- Circuit text is drawn with SupportLib's fonts (`CFontFamily`, `CFont`; turned text through `EFontTurn`), as
  sprites; zoomed sizes round to whole pixels.

## Working in these repositories

<!-- This section is the same in every Codaphela repository's CLAUDE.md: change them together. -->

- Several Claude sessions work in these checkouts at once, on the main branch (no private branches or worktrees).
  Run `git status` before touching a file and leave other sessions' uncommitted work alone.  Stage and commit only
  your own files, by path: `git add <paths>` and `git commit -m "..." -- <paths>`; never `git add -u`/`-A` or
  `commit -a`, and not `repos.py commit` (it stages everything).  Check `git show --stat HEAD` after.
- Commit messages have no Co-Authored-By line.  Make commits logical: one change each, its tests with it.
- Bring work from a copy into the main checkout with a 3-way merge (`git merge-file`, or `diff -u base mine |
  patch`), never by copying files over it: another session may have changed the target since.
- Before building a step of a shared plan, `git fetch` and read `git log HEAD..origin/<branch>` for the plan's
  files: a session on another machine may have done it.
- Every plan starts with its status lines, before its title: `Status: <state> <date> — <what is done, or why>`, the
  state one of in progress, not started, parked, finished, won't do or reference (a record or rulings), then
  `Next:` and `Waiting on the user:` lines when there are any.  A new plan is written with them, and the commit that
  builds a step of a plan, or parks or ends it, updates them (a finished plan kept as a record has the Status line
  only).  `python3 ../CommonLibraries/plans.py` lists every repository's plans from them (the plan of plans; `-all` adds the finished
  ones).
- The shared build folders (`../build/*`) can hold binaries linked from another session's half-finished edits.  A
  failure seen only there: build the same sources in a private build folder; if that passes, rebuild the shared one
  clean.  Tests rewrite `Output/` in their project folder: run from a copy of that folder when another session may
  be running the same suite.
- Build, run and measure in Release x64 by default; Debug for full test sweeps or chasing a problem.  Say which build
  a number came from.  A speed claim that feeds a decision needs a like-for-like A/B (same commit but the change, in
  the whole test program) judged by instruction counts (callgrind) with the clock beside them.
- Never add or change a `.inspections` file, which turns the Analyse command's checks off for a folder, unless told to.
  Keep one finding out with a `//noinspection <Check>: <reason>` comment, and say if a check looks wrong for the code.
- A decision the user states while planning settles that question only: plan with them, and wait to be told to
  build.
- Put decisions to the user one at a time, each explained plainly (what changes, what it costs), with the
  recommended option first, especially outside their speciality.
- Show images as full `file://` paths to the real files; don't make enlarged copies.
- Every tracked file says what it is (`HCP65/Website/tools/check_files.py`, in the website's build): an item of its
  project (plans and notes too), test data, or a row of the `README.md` of a folder above it, whose table
  (`| Files | Are | From |`) says source, generated (with the command and its inputs) or third-party (with where from
  and which version).
- Code files are LF.  `.sln`, `.vcxproj` and `.filters` keep their own line endings and BOM: most are CRLF with a BOM,
  but some are LF (WindowLib's, the IDE's, LogiCim's, many of HCP65's) and some `.sln` have no BOM.  Edit them as
  bytes, matching the file (`git ls-files --eol` says which), and check `git diff --stat` shows only your lines.
  Test `Input` files are kept byte for byte.
- A thread object (a `CWorkerThreadJobs` or `CNativeThread` field or global) is marked for the Analyse command's
  ThreadRole check (`BaseLib/ThreadRole.h`; CommonLibraries' `ThreadSafetyPlan.txt` step 26): `THREAD_NAME(Name);`
  beside it declares its thread and `THREAD_ROLE(Name);` goes on the line above it; a function handing a job on to it
  through a function pointer has `THREAD_RUNS(Name);` above its declaration, and one waiting for a thread by other
  means (a condition variable) `THREAD_WAITS(Name);`.  A mark goes before a declaration, never in a function's body.
