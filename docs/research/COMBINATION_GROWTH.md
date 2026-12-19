# How a table of every combination stays affordable

Research for the every-use table's growth, lines × uses² × places² (`docs/architecture/every-use.md`), after a reviewer suggested grouping its cases by their ownership relationship. Checked Dec 18 2026 through a web search's summaries, not by reading the papers themselves.

| Way | What it says | For the every-use table |
|---|---|---|
| Covering arrays, NIST (Kuhn, Wallace, Gallo 2004; SP 800-142) | Most faults need one or two factors to meet; all 4- to 6-way combinations found every fault the exhaustive tests found; none seen needing more than six ([NIST](https://csrc.nist.gov/projects/automated-combinatorial-testing-for-software/combinatorial-methods-in-testing/interactions-involved-in-software-failures), [slides](https://csrc.nist.gov/CSRC/media/Projects/cyber-supply-chain-risk-management/documents/SSCA/Fall_2019/WedAM2.2_kuhn.pdf)) | Saves little here: a case has five factors (line, two places, two uses), each with many values, so 4-way coverage is near the whole table; and MISTAKES row 60's bug needed all five |
| Grouping by what the checker sees (equivalence classes) | One case for each group the test calls alike *(from memory)* | Cost grows with the groups, not the places; but it trusts the test's groups to be the compiler's, and row 60's bugs were in cases the test would have grouped with ones that passed |
| Running the slow check only when its code changed | The suite runs the random programs only when freeing code changed (`FREEING_PATHS`, the user's choice, Dec 13 2026) | Cost grows with what changed; in phase 4 nearly every branch changes `src/check/`, so it would save little yet |
