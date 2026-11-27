# MISRA C plan

Prompt for a Claude Code session, run from a local clone of this repo.

```
I want to bring my Kalman-Filter firmware (this repo, bare-metal STM32F429,
NUCLEO-F429ZI) to MISRA C:2012 compliance, as a learning project and to earn
a resume bullet. Work on the `misra` branch (it already exists and contains
this plan); leave main untouched.

Tools: cppcheck with its MISRA addon (`pip install cppcheck` gives cppcheck
2.x with addons/misra.py). My MISRA-C course repo (github.com/noaros/MISRA-C)
has examples/misra.sh, which runs the addon on given files.

Work in small iterations so I learn as we go:
1. Baseline: run the MISRA checker on src/ (firmware only) and give me a
   summary of violations grouped by rule, with a plain-English explanation of
   each rule. Record the baseline counts.
2. For each rule, we decide together: fix it, or record a justified deviation
   (e.g. register access via integer-to-pointer casts). Don't fix anything
   until I agree.
3. Fix in small batches, one commit per batch. After each batch, re-run the
   checker, run `make test`, and run `make` to confirm the firmware still
   builds. Flash and check on the board when I ask.
4. Write MISRA.md in the repo: before/after counts, rules fixed, and every
   deviation with its rationale.
5. At the end, give me the final numbers so I can write the resume bullet.
```
