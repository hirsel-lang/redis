# Third-party notices

The original Hirsel source in `hirsel.ai/redis` is licensed under the MIT license.

## Valkey

- **Upstream:** https://github.com/valkey-io/valkey
- **Revision:** `9.2.2` (`c949477343c6fcdd984530d905f8b73f35951da8`)
- **Files:** `glob.hirsel`, `commands.hirsel`, `compact.hirsel`, `snapshot.hirsel`, `restore.hirsel`, `journal.hirsel`, `replay.hirsel`, `disk.hirsel`
- **Status:** Changed — reply wording, command semantics, glob matcher, command table, and RDB/AOF file formats ported and adapted to Hirsel.
- **License:** BSD-3-Clause — full upstream license text in [`licenses/VALKEY-LICENSE`](licenses/VALKEY-LICENSE).

## fpconv

- **Upstream:** https://github.com/night-shift/fpconv
- **Revision:** `066e1d34602263adca78e13faee6db255ddcdef9`
- **Files:** `number.hirsel`
- **Status:** Changed — Grisu2 shortest float formatting and `POWERS` table ported and adapted to Hirsel.
- **License:** BSL-1.0 — full upstream license text in [`licenses/FPCONV-LICENSE`](licenses/FPCONV-LICENSE).
