# Project templates

Generated game projects are produced by the embedded build toolchain
(`toolchain/include/vstg/toolchains/project_generator.hpp`, CLI `vstg init`).
The default `starter` template generates a playable vertical slice:

```
splash → title → main menu → story prologue → stage (waves, boss, spell card)
       → stage clear → ending scene → ending screen
```

A generated example is checked in at [`../examples/StarterProject`](../examples/StarterProject).

The Designer calls the generator from **File → New Project…**; every generated
folder is self-building (`scripts/build.sh` / `scripts/build.bat`) and can be
opened directly (`project.vstg.json` at its root).
