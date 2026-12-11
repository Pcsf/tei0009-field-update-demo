---
slug: tei0009-field-update-demo
title: TEI0009 field-update demo
tier: E4
phase: complete
progress: 42/42
iteration: 3
context_sufficient: true
interview_invoked: false
principal_stated_goal: "The goal is to make this design power-fail-safe."
principal_stated_goal_source: explicit-revision
principal_stated_goal_signal: 2
principal_stated_goal_locked: 2026-08-21T06:28:04Z
---

# ISA — TEI0009 field-update demo

## Problem

The Arty Z7 demo is a field-update design that has been made to survive pulled
cables, cut power and reset storms, with an evidence table to prove it. Its
value is the design — four ICDs, a nine-step pipeline whose ordering *is* the
safety property, a golden image unwritable by construction, and the F1..F11
fault campaign — and that half is board-agnostic.

The other half is not. It rests on a hard ARM PS: a BootROM that searches the
flash, an FSBL that can be hooked, and a MultiBoot register that selects a slot.
The Cyclone 10 LP has none of these, so the processor, the boot arbiter and the
network stack all have to be re-founded rather than ported. Two of those are now
settled and proven in isolation — Nios V/m, and a LiteEth MAC — and neither has
ever run in this design.

The flash topology is different in a way that changes the design rather than
just its addresses. The Arty keeps golden, update and boot state in one 16 MB
device that the PS boots from. Here the FPGA configures from a 2 MB EPCQ16 and
from nothing else; the 16 MB IS25LP128F is an ordinary user peripheral on bank 7
that the configuration logic cannot reach. Both bootable images must therefore
fit in 2 MB, compressed, and the staged download belongs somewhere else entirely.

The update transaction itself survived interrupted application writes and an
erased boot-state record, but the former SOF-based two-image JIC left address
zero erased and therefore did not configure the FPGA after power returned. That
was the remaining gap: power-fail safety requires autonomous recovery, not merely
a safe durable record recoverable after loading a SOF over JTAG. The raw-data
manufacturing JIC now closes that gap and the physical F5/F10 reruns pass.

## Vision

A board on a bench with a network cable and nothing else attached. A new image
is published; the board takes it, verifies it, installs it and reboots into it
unattended. Pull the cable mid-transfer, cut the power mid-write, hammer the
reset button — it comes back, every time, and says which slot it is running and
why. The same evidence table the Arty demo carries, executed on this board, with
the rows that found defects there re-run here rather than assumed.

## Out of Scope

Cryptographic authentication of the update. The manifest is integrity-checked,
not signed, exactly as on the Arty; the format is versioned so a signature is a
format bump rather than a redesign. The LiteX/VexRiscv branch — Nios V replaced
it. LiteEth's hardware UDP/ICMP core: the MAC only, so lwIP and the existing
network code survive. Nios II. Partial reconfiguration and the configuration
watchdog's ICAP paths. Booting from the 16 MB QSPI, which the hardware cannot
do. Porting the Zynq FSBL concepts literally — the arbiter is re-founded on
remote system upgrade, not translated.

## Principles

- A recovery path is demonstrated, never argued. The evidence table exists
  because the paths were made to happen on hardware.
- The ordering of the pipeline is the safety property, not an implementation
  detail. Marking the slot invalid before writing it is what makes a power cut
  survivable.
- Golden is unwritable by construction, in code, at every call site — not by
  discipline and not with a force argument.
- One rule is written once. The F6 defect existed in two files and fixing one
  moved it rather than removed it.
- A campaign is re-run after anything in it changes. The F11 regression was
  introduced by the fix for F9 and stayed invisible because nothing re-ran the
  earlier cases.
- A claim carries the version and the device it was proven on.

## Constraints

- **The EPCQ16 is the only bootable device, and it is 2 MB.** Golden and update
  configuration images must both fit in it, compressed, together with whatever
  the arbiter needs. Compression is not an optimisation here; it is what makes
  the layout possible. The ratio worsens as the design fills the device, so this
  is re-measured against the real design, never carried over from the bring-up
  measurement.
- The boot arbiter mechanism is `altera_remote_update`, which is unlicensed in
  Quartus Lite. It must be driven from the Nios V rather than System Console.
- No Triple-Speed Ethernet. The MAC is the committed LiteEth core: AXI-Lite,
  MII, and **bus-slave only** — the processor copies packets to and from SRAM
  slots inside the core, so there is no DMA master and no coherency question.
- lwIP runs `NO_SYS=1`, so `etharp_tmr()` must be driven by hand or ARP
  resolution deadlocks after a single lost request while `udp_sendto()` keeps
  returning `ERR_OK`. This is recorded, was expensive to find, and is not to be
  rediscovered.
- Nothing in `mk/` may name this board, device family, part number or project.
- Hand-written RTL is VHDL-2008. Generated cores — Platform Designer output and
  the LiteEth Verilog — stay exactly as emitted.
- An unconditional recovery path must exist and be identified before anything is
  written to flash in the field. On the Arty it is a jumper to JTAG.
- The manufacturing artifact must place a cold-bootable recovery page at the
  address the TEI0009 actually reads while preserving the marked application
  page at `0x100000`.
- The field updater's golden-region write guard is not weakened to solve factory
  programming; manufacturing and field-write authority remain separate.

## Goal

"The goal is to make this design power-fail-safe." The TEI0009 must cold-boot
recovery from the exact deployed configuration-memory artifact, hand over to the
application and back, and autonomously recover after the directly injected F5
and F10 power cuts without any JTAG SOF load.

## Criteria

- [x] ISC-1: The two configuration images and the arbiter's state both fit in
      the EPCQ16, measured against the real design rather than the bring-up
      design, with the compressed sizes and the remaining margin recorded.
- [x] ISC-2: The flash map is written down as an ICD: which region each device
      holds, who may write it, and the erase granularity of each.
- [x] ISC-3: The golden configuration image is unwritable by the field code —
      every write accessor range-checks and refuses, with no force argument.
- [x] ISC-4: A boot-state record with magic and CRC exists, and a record that is
      absent, corrupt, or in a previous format degrades to factory-fresh and is
      rewritten — with the two cases reported distinctly.
- [x] ISC-5: `altera_remote_update` is instantiated and driven from the Nios V,
      proven by reading back the page-address register the processor wrote.
- [x] ISC-6: A deliberate reconfiguration into the update page happens on
      command and the board comes up in that image, reporting which slot it is.
- [x] ISC-7: The arbiter decides its role by asking whether it is the update
      image, never by asking whether it is not golden — the F6 rule, written
      once and grep-verified to exist in exactly one place.
- [x] ISC-8: `boot_attempts` reaching its maximum falls back to golden, and the
      board says why in a message that survives the reset that carries out the
      decision — the F7 lesson.
- [x] ISC-9: The LiteEth MAC is integrated into the Platform Designer system on
      AXI-Lite and the design fits and meets timing on the 10CL055.
- [x] ISC-10: MDIO brings the PHY up and link state is readable by software.
- [x] ISC-11: lwIP runs on the LiteEth driver and a UDP echo round-trips, with
      `etharp_tmr()` driven and ARP resolving from a cold boot.
- [x] ISC-12: `tftp_get` retrieves the manifest and an image over the network.
- [x] ISC-13: The manifest is parsed as format 1 — `{sha256, length, version}` —
      and a downgrade is refused unless explicitly forced.
- [x] ISC-14: The image hash is verified before any flash write, and a mismatch
      or a short length aborts with flash untouched.
- [x] ISC-15: The pipeline's ordering is preserved: the slot is marked invalid
      before it is erased, and committed only after a read-back hash matches.
- [x] ISC-16: The four control-channel verbs work over UDP, role-gated, with
      verbs carrying no operands.
- [x] ISC-17: A hostile or careless client cannot brick the board, hang the
      pipeline, or write outside the update region.
- [x] ISC-18: The unconditional recovery path is identified and demonstrated on
      this board before any field write is enabled.
- [x] ISC-19: The fault campaign is re-executed on this hardware, with every row
      observed rather than argued, and the results recorded in an evidence table
      naming what was injected and what happened.
- [x] ISC-20: The F11 case specifically — a complete slot with a disagreeing
      record — is recoverable by some verb, since that is the regression the
      Arty campaign left unproven.
- [x] ISC-21: The ICDs are updated for this target: the boot arbiter and the
      flash map are rewritten, the control channel and manifest are confirmed
      unchanged or amended.
- [x] ISC-22: Anti: no board, device or project name enters `mk/`.
- [x] ISC-23: Anti: the golden image is never written by any field path — proven
      by attempting it and being refused, not by reading the code.
- [x] ISC-24: Anti: the network is never a boot dependency — the board boots and
      is usable with no server and no cable.
- [x] ISC-25: Anti: no claim in the evidence table is recorded from reasoning;
      every row names the injection and the observation.
- [x] ISC-26: An Avalon-MM wrapper around `altera_asmi_parallel` gives the
      processor read, page-write and sector-erase against the configuration
      device, proven by reading back the device's own silicon ID rather than by
      the wrapper reporting success.
- [x] ISC-28: The wrapper's read, page-write and sector-erase are demonstrated
      against the real configuration device: a sector inside the window is
      erased, programmed, and read back byte-for-byte, and the device's erase
      unit is measured rather than assumed.
- [x] ISC-27: That wrapper is verified in simulation against a flash model
      before it is ever pointed at the real device, because it is the one
      component whose defect corrupts the only thing the board can boot from.
- [x] ISC-29: One reproducible manufacturing artifact contains recovery at
      `0x000000` and the marked application page at `0x100000`; programming
      verification and an independent Examine capture confirm both configuration
      regions reached the EPCQ16 while preserving the separate boot-state sector.
- [x] ISC-30: A physical power cycle with no JTAG SOF load cold-configures the
      FPGA and makes recovery `STATUS` reachable.
- [x] ISC-31: From that cold-booted artifact, `SWITCH` reaches application mode
      and the watchdog service counter advances.
- [x] ISC-32: From that application boot, `GOLDEN` autonomously returns to
      reachable recovery.
- [x] ISC-33: F5 power loss during application-sector erase autonomously returns
      to recovery with the durable record aimed at golden, and a fresh update
      restores a runnable application.
- [x] ISC-34: F5 power loss during application-page program autonomously returns
      to recovery with the durable record aimed at golden, and a fresh update
      restores a runnable application.
- [x] ISC-35: F10 power loss after boot-state-sector erase autonomously starts
      recovery, distinguishes the absent record, and rewrites one valid golden
      record.
- [x] ISC-36: Anti: the boot-layout fix does not make the golden region writable
      through any field path.
- [x] ISC-37: Every factual statement in the README files and the interface
      documents agrees with the code at the same revision: an independent
      claim-by-claim read against the code leaves no confirmed mismatch open.
- [x] ISC-38: The top-level README explains the field update to a reader
      without the repository open: the mechanism in plain terms, a system
      figure, the update steps with what each touches, the start decision, the
      partition figure of the configuration device, the boot-state record
      layout, and what is standard and what is custom against a network boot,
      TFTP and the vendor's firmware-upgrade mechanism.
- [x] ISC-39: Anti: the documentation pass changes no code: the change set
      holds only documentation files and the `mk` submodule pointer.
- [x] ISC-40: The `mk` framework is at its current upstream commit and every
      make target of every design produces the same recipe as before the bump.
- [x] ISC-41: Anti: the public mirror carries no personal information: every
      author, committer and file reachable from any public branch uses the
      public identity only.
- [x] ISC-42: The public GitHub repository is a push mirror of the private
      origin and its default branch equals the origin's.

## Test Strategy

| isc | type | check | threshold | tool | anchors_to |
|-----|------|-------|-----------|------|------------|
| ISC-1 | command | `make cfgmem` on the real design, both images | combined size + state fits 2 MB, margin recorded | make + ls | Constraints |
| ISC-2 | file | read the flash-map ICD | every region, writer and granularity present | Read | Goal |
| ISC-3 | code | grep every write accessor for the range check | zero call sites without it, no force argument | grep | Principles |
| ISC-4 | command | corrupt the record on hardware, reboot | reports the case, degrades to golden, rewrites | serial capture | Goal |
| ISC-5 | command | write then read the RSU page-address register from software | read-back equals what was written | serial capture | Goal |
| ISC-6 | observation | issue the switch, watch the board | comes up in the update image and says so | serial capture | Vision |
| ISC-7 | code | grep for the role decision | exactly one site, expressed as "am I the update" | grep | Principles |
| ISC-8 | command | build an image that hangs, let attempts exhaust | falls back to golden, reason visible in the log | serial capture | Goal |
| ISC-9 | command | `make sta` on the full design | rc=0, `.sof` produced, timing met | make | Goal |
| ISC-10 | command | read PHY status over MDIO from software | link up reported with a cable, down without | serial capture | Goal |
| ISC-11 | command | UDP echo from the host, from a cold boot | round-trips; ARP resolves without a host-initiated ping | host + serial | Constraints |
| ISC-12 | command | publish a manifest and image, run the transfer | both retrieved, lengths match | host + serial | Goal |
| ISC-13 | command | publish an older version, then an identical one | older refused, identical skipped, force overrides | host + serial | Goal |
| ISC-14 | command | corrupt the image, and truncate it | both abort before any write; flash unchanged | host + serial | Goal |
| ISC-15 | command | run the pipeline on hardware and read it against the ICD | invalidate precedes the first EPCQ erase, commit follows the read-back digest, EPCQ counters unmoved until staging verifies | serial capture + Read | Principles |
| ISC-16 | command | send each verb in each role | correct action or refusal per the ICD | host | Goal |
| ISC-17 | command | malformed, oversized and flooded requests | no hang, no write outside the region, board survives | host | Goal |
| ISC-18 | observation | exercise the recovery path on the board | board restored from a deliberately broken state | bench | Constraints |
| ISC-19 | observation | execute each fault row on hardware | every row observed, none inferred | bench + serial | Vision |
| ISC-20 | command | interrupt an update to leave a complete slot with a stale record | some verb recovers it | bench + serial | Principles |
| ISC-21 | file | read the ICDs | arbiter and flash map rewritten for this target | Read | Goal |
| ISC-22 | code | grep the `mk/` diff for names | zero matches, probe validated | grep | Constraints |
| ISC-23 | command | attempt a golden write from the field path | refused with a range error | serial capture | Principles |
| ISC-24 | command | power on with no cable and no server | boots, console usable | bench | Vision |
| ISC-25 | file | read the evidence table | every row names injection and observation | Read | Principles |
| ISC-26 | command | read the configuration device's silicon ID through the wrapper | ID matches the datasheet value for the fitted part | serial capture | Goal |
| ISC-28 | command | erase, program and read back inside the window on hardware | read-back equals what was written; the erase boundary is located | serial capture | Goal |
| ISC-27 | command | `make sim` on the wrapper testbench | passes against a flash model, red before the fix | make + questa | Principles |
| ISC-29 | command | generate, program and independently examine the manufacturing artifact | recovery begins at `0x000000`; marked application begins at `0x100000`; examined configuration bytes match and boot state is preserved | make + Quartus CPF/programmer | literal |
| ISC-30 | observation | remove and restore board power without loading a SOF, then poll `STATUS` | recovery answers from autonomous cold configuration | bench + host | literal |
| ISC-31 | command | issue `SWITCH` after ISC-30 and poll `STATUS` | application role answers and `wdt_kick` advances | host | literal |
| ISC-32 | command | issue `GOLDEN` after ISC-31 and poll `STATUS` | recovery role answers without JTAG intervention | host | literal |
| ISC-33 | observation | cut power between unmatched application-erase begin/complete markers, then restore power and update | autonomous recovery reports golden; fresh update and switch reach application | bench + console + host | literal |
| ISC-34 | observation | cut power between unmatched application-program begin/complete markers, then restore power and update | autonomous recovery reports golden; fresh update and switch reach application | bench + console + host | literal |
| ISC-35 | observation | erase boot-state sector, cut power before record program, then restore power | autonomous recovery reports absent state and exactly one repair erase/write | bench + console + host | literal |
| ISC-36 | command | attempt a field-path write at `0x000000` after the boot-layout change | fabric refuses it and examined golden bytes remain unchanged | host + Quartus examine | literal |
| ISC-37 | review | a reader who did not write the documents checks each changed statement against the code and reports mismatches with file and line | zero confirmed mismatches left open | independent read-only audit | judged |
| ISC-38 | command | `grep -c` for the section headings and the figure blocks in `README.org` | every listed part present | grep | literal |
| ISC-39 | command | `git show --stat` of the change set | only `.org`, `.md` and `mk` | git | literal |
| ISC-40 | command | `make -n` of every target in every design directory under the old and the new `mk`, compared; `make test` under GHDL | all recipes identical; test passes; a planted recipe change is detected | make, diff, GHDL | literal |
| ISC-41 | command | list author and committer of every commit on every public branch; scan tracked files for name, personal address and home path | public identity only; zero hits; a planted hit is detected | git, grep, GitHub API | literal |
| ISC-42 | command | origin lists a push mirror with no sync error; `git ls-remote` of both sides | same commit on the default branch | Forgejo API, git | literal |

## Features

| name | description | satisfies | depends_on | parallelizable |
|------|-------------|-----------|------------|----------------|
| flash-map | Measure the real design's compressed size; define and document the two-device map | ISC-1, ISC-2 | — | false |
| asmi-wrapper | Avalon-MM wrapper around ASMI Parallel, simulated before use | ISC-26, ISC-27, ISC-28 | flash-map | false |
| flash-access | Write accessors for the EPCQ16 and the staging QSPI, with the golden guard | ISC-3, ISC-23 | asmi-wrapper | false |
| boot-state | The record, its CRC, and its degradation behaviour | ISC-4 | flash-access | false |
| boot-arbiter | Remote system upgrade driven from the Nios V; role decision; fallback and its reporting | ISC-5, ISC-6, ISC-7, ISC-8 | boot-state | false |
| mac-integration | LiteEth into Platform Designer on AXI-Lite; constraints; fit and timing | ISC-9 | — | true |
| net-stack | LiteEth driver, lwIP with the ARP timer driven, MDIO and link | ISC-10, ISC-11 | mac-integration | true |
| transfer | TFTP client and manifest parsing, including the version policy | ISC-12, ISC-13 | net-stack | true |
| pipeline | The nine steps in order, hashing, and the commit | ISC-14, ISC-15 | transfer, boot-arbiter | false |
| control-channel | The four verbs, role gating, and bad-weather behaviour | ISC-16, ISC-17 | pipeline | false |
| recovery | Identify and demonstrate the unconditional recovery path | ISC-18 | asmi-wrapper | true |
| campaign | Re-execute the fault matrix on this board and record it | ISC-19, ISC-20, ISC-24, ISC-25 | control-channel, recovery | false |
| docs | ICDs rewritten for this target; genericity audit | ISC-21, ISC-22 | campaign | false |
| power-fail-safe deployment | Build and prove the cold-bootable two-image manufacturing path, then rerun the failed physical faults | ISC-29, ISC-30, ISC-31, ISC-32, ISC-33, ISC-34, ISC-35, ISC-36 | campaign | false |

## Decisions

- **Documentation pass, framework bump, and what is still open for the public
  mirror (2026-12-11).** The documents were checked against the code by three
  independent read-only audits (311 statements: 240 consistent, 33 wrong, 38
  not settled from the tree) and corrected; the code was not touched. The
  top-level README was rewritten from a bring-up journal into the entry point.
  Findings that are about the code, not the documents, were left in place and
  are listed under the README's open points or reported to the owner: the
  factory boot address constant `0x000020` against a factory page at
  `0x000000`; the start-up console line that prints a 5000 ms ARP interval
  while the code uses 1000 ms; a `.gitignore` entry naming a script at a path
  it does not have. `mk` moved from `429bccb` to `7f399b0`: `make/quartus.mk`
  is byte-identical between the two, and 85 of 85 dry-run recipes across the
  five designs are identical. Hardware was not needed for that conclusion; a
  build in the container and one `make program` would confirm it on the bench.
  ISC-41 and ISC-42 are open: the repository became public with its original
  history, which does not carry the public identity, and no push mirror is
  registered. Rewriting published history and registering the mirror both
  wait for the owner.
  Later the same day, on the owner's go: the history was replaced by one
  commit under the public identity (the two component `AUTHOR` properties
  changed to it, nothing else), the side branch was removed, and the push
  mirror was registered; ISC-42 is closed. ISC-41 stays open: every public
  branch is clean, but GitHub still serves the replaced commits to anyone who
  asks by hash, and its public activity list names those hashes. Only
  deleting and recreating the GitHub repository, or a clean-up by GitHub,
  removes them.
  The owner then chose the first: the GitHub repository was deleted, created
  again empty and public under the same name, and filled by the mirror. The
  replaced commits are no longer served and the activity list starts at the
  new repository; ISC-41 is closed.

- **F5 now passes both destructive cuts with autonomous recovery
  (2026-08-21).** The erase cut ended with 46 begin markers and 45 completes,
  unmatched inside sector erase at `0x190000`. Cold power-on autonomously
  answered as recovery with the record still aimed at golden; a normal update
  installed version `0x0002000F`, and `SWITCH` reached application. The program
  cut ended with 70 begin markers and 69 completes, unmatched inside page
  program at `0x104500`. Cold power-on again answered as recovery/golden; a
  normal update installed `0x00020010`, and `SWITCH` reached application with
  `wdt_kick` advancing 96→118. Neither recovery used a JTAG SOF load.

- **The raw-data manufacturing JIC closes the autonomous boot defect
  (2026-08-21).** Two physical power cycles were run after CRC-verified
  programming. With the preserved record aimed at application, cold power-on
  autonomously reached application mode and serviced the watchdog. `GOLDEN`
  returned to recovery, `SWITCH` returned to application with `wdt_kick`
  advancing, and another `GOLDEN` returned to recovery. With the record then
  aimed at golden, a second physical power cycle directly cold-booted reachable
  recovery with no JTAG SOF load. The boot-layout mechanism is no longer an open
  hypothesis. The destructive F5 erase/program and F10 reruns subsequently
  closed on autonomous cold recovery, as recorded above.

- **A page-aware POF is wrapped as raw Intel HEX inside the manufacturing JIC
  (2026-08-21).** Quartus rejects direct POF-to-JIC and forces a SOF-based JIC's
  factory page to `0x20`. It does accept a POF converted to Intel HEX as a raw
  `hex_block`. The generated JIC's RPD matches the page-aware POF's 1,807,235
  bytes exactly and pads only with `0xFF`; the checksum is identical. JTAG
  programming completed with CRC verification. A separate full-device Examine
  matched every byte below the boot-state sector; the only difference was the
  existing 16-byte durable record at `0x1F0000`, which the programmer correctly
  preserved because that sector is blank in the manufacturing source.

- **refined: principal_stated_goal (2026-08-21).** Was "let's continue with
  the field update demo implementation, now using Nios V"; now "The goal is to
  make this design power-fail-safe." Transaction safety without autonomous cold
  recovery no longer satisfies done. The manufacturing artifact, cold boot,
  handover in both directions, F5 erase/program cuts, F10 record cut, and the
  unchanged golden-region field guard are explicit open claims.

- **The control channel is unauthenticated by decision (2026-08-20, principal).**
  The campaign surfaced that a repeated `UPDATE` from any client can take the
  commit-only path against a stale record and move `slot` from golden to
  application — a durable change to which image boots, costing one boot-state
  sector erase. Ruled acceptable: *"no need for client authentication for this
  project. FW integrity and version are what needs to be verified."* The bytes
  committed to are the ones the pipeline hash-verified, and version policy
  governs what may replace them. Recorded in the ICD's security posture as a
  reachable outcome rather than left as an unstated gap, because the previous
  wording claimed the worst case was an install of the already-published image.

- **A counter that counts attempts cannot answer a question about effects
  (2026-08-20).** `STATUS` was given flash-activity counters so ISC-17 could be
  observed rather than argued, and the first campaign appeared to fail with
  `cfg_write` moving 6 to 9. An idle control with no traffic at all showed the
  counter climbing anyway — 11, 14, 16, 19, 21 across eighty seconds. The cause
  was the loop's own golden-region write probe, which `asmi_write()` counts
  before the RTL window guard refuses it, so a refused write and an accepted one
  were indistinguishable. The probe is now gated behind `PROTECTED_REGION_PROBE`,
  default off, like every other probe in that file. The general form: an
  instrument built to prove a negative has to be shown moving on a positive
  first, and it has to count the thing the claim is about.
- **The factory page holds a stale recovery image, and that turns `GOLDEN` into
  a one-way door (2026-08-20).** Observed, not argued. Before `GOLDEN` the record
  read `installed=0x00020003`. After `GOLDEN` reconfigured into the factory page
  and the bench was reprogrammed, it read `slot=GOLDEN reason=NONE
  installed=0x00000000` — the slot selection survived, the reason and the
  installed version did not.

  The factory page was written long before the control channel and before the
  current record format. It brings up no network, so a board that has taken the
  escape hatch cannot be talked to at all; and ISC-13 already recorded this
  firmware generation rewriting a previous-format record with
  `installed_version=0`, which is exactly the transition seen here. The
  application image is still physically in the slot and still verified; the
  record no longer knows it, so `SWITCH` would now refuse with *no application
  image installed*.

  This is not a control-channel defect — every verb did what the ICD says — but
  it is the F11 shape the campaign exists to catch, arriving from a direction the
  campaign had not aimed at: not an interrupted write, but a *recovery image
  older than the record it inherits*.

  **Resolved 2026-08-20 by refreshing both pages.** A two-image `.jic` was built
  from current sources — factory 757,082 bytes at `0x20`, application 757,145 at
  `0x100000` — and written with CRC verification. The retest was the same
  sequence that had failed: install from the factory image, `SWITCH` into the
  application page, `GOLDEN` back. `installed=0x00020003` survived all of it, and
  the record returned reading `slot=GOLDEN reason=OPERATOR` rather than a zeroed
  version and a lost reason. `SWITCH`'s refusal precondition — no application
  image installed — is no longer met, so the escape hatch is reversible instead
  of terminal.

  The standing lesson is about the artefact rather than the code: a two-image
  design has *two* images to keep current, and a factory page is the one nothing
  in the normal build loop ever rewrites. It went stale silently because every
  routine step — `make program`, `niosv-download`, the field pipeline — touches
  the other one.

- **The fast-corner hold violation is closed, by slowing the data rather than
  the clock (2026-08-19).** The failing path was `maccore_int_rst` into about
  twenty bits of `maccore_bus_errors[*]`. Inside the generated MAC, `sys_clk`
  and `por_clk` are both plain aliases of one input port, but they survive
  synthesis as two nets and global promotion is a per-net decision: `sys_clk`
  drives 457 clock pins and earns its own global, `por_clk` drives one and is
  absorbed into the parent `clk` network. Launch and capture therefore sat on
  different clock trees 1.018 ns apart, and that skew was the entire hold
  requirement.

  Two conjectures failed before the right one. Refusing the `sys_clk` promotion
  removed the second tree and made hold worse at every corner, because those 457
  clock pins then rode local interconnect — the duplicate global is load-bearing.
  Renaming on the integration side cannot reach the split at all, because both
  aliases live inside the generated file and our code only touches the port.

  What worked was treating it as what it is: hold is short of *data* delay, and
  the data here is a high-fanout reset. Promoting `maccore_int_rst` itself onto a
  global network adds insertion delay to the data side and equalises its arrival
  at every load. One line in `pins.qsf`, no generated code touched, no dependency
  on regenerating the core, and it survives regeneration.

  | Corner | Before | After |
  |--------|--------|-------|
  | Slow 1200mV 85C | 0.248 | 0.414 |
  | Slow 1200mV 0C | 0.170 | 0.396 |
  | Fast 1200mV 0C | -0.061 | 0.148 |

  Setup pays for it and can afford to: 9.096/9.629/14.443 becomes
  7.302/7.937/14.453 against a 40 ns period. Total negative slack is 0.000 on
  every clock at every corner, `Critical Warning (332148)` is gone, unconstrained
  paths remain zero, and the board runs the new bitstream.

- **Staging-flash pins are excluded from the system-clock analysis, deliberately
  (2026-08-19).** The SPI controller generates `F_CLK` and samples `F_IO1` on its
  own edges at 6.25 MHz, so the board pins form a source-synchronous peripheral
  interface rather than a contract against the 25 MHz system clock. `timing.sdc`
  false-paths them and the interface is validated at the pins on hardware — the
  JEDEC read, the page program/read-back, and the 4 KiB erase-boundary check.
  The alternative, inventing input and output delays for a self-clocked
  interface, would produce numbers with no measurement behind them.

- 2026-08-18 — A design with no pin constraints configures cleanly and does
  nothing. The updater project had no `QUARTUS_QSF_EXTRA`, so `clk` was placed
  on an arbitrary pin with no oscillator behind it: `Configuration succeeded`,
  a silent JTAG UART, and no way to tell it from a dead processor. The clock
  rate was also corrected from 50 MHz to the 25 MHz measured on this board.
- 2026-08-18 — The probe reports in a loop rather than once at reset. The JTAG
  UART delivers nothing without a terminal attached, and attaching one holds the
  cable so the programmer cannot configure the device — so a single startup
  banner is unobservable. Repeating means whatever attaches later still sees it.

- 2026-08-18 — The ASMI IP owns the active-serial pins. `gui_use_asmiblock`
  reads as "route the ASMI signals to the top level", so leaving it at 1 hands
  the pins out and the design must instantiate `cyclone10lp_asmiblock` itself —
  which VHDL cannot do, because the family's component package does not declare
  it. At 0 the IP instantiates the block internally, the pins never reach the
  top level, and they need no constraint.
- 2026-08-18 — Platform Designer conduits pair one interface to one interface
  by signal role, so the wrapper declares seventeen conduit interfaces rather
  than one carrying seventeen signals, and none of them may declare an
  associated clock or reset — ASMI's declare none, and PD refuses to pair a
  conduit that has a clock domain with one that has not.
- 2026-08-18 — `QSYS_SEARCH_PATH` is passed by `scripts/qsys_generate.sh`
  rather than from a make recipe. `--search-path` needs a trailing `$` to keep
  the standard library, and that character cannot survive a define, an `$(eval)`
  and a shell; `QSYS_IP_SEARCH_PATH` is not an alternative because Platform
  Designer ignores it.

- 2026-08-18 — The ASMI engine is byte-serial with a 24-bit address:
  =addr[23:0]=, =datain[7:0]=, =dataout[7:0]=, =rdid_out[7:0]=, read via
  =read=/=rden=/=data_valid=, write via =wren=/=write=/=shift_bytes=. It also
  raises =illegal_write= and =illegal_erase= itself, so the wrapper's guard is a
  second line rather than the only one. Read off the generated
  `asmi_probe_asmi.v`, not from documentation.
- 2026-08-18 — The write guard bounds are VHDL generics, not registers. A
  software-writable guard is not a guard, and the wrapper is the single point
  every field write to the configuration device passes through.
- 2026-08-18 — A refusal is sticky and cleared by an explicit command rather
  than by reading the status register. The testbench caught the read-to-clear
  version: two readers race for the bit, and this is the bit that reports the
  design refusing to touch the only bootable device.
- 2026-08-18 — Framework defect found and fixed while running the first
  simulation: `GHDL`, `VSIM`, `VCOM`, `VLOG`, `VLIB` and `VIVADO` were used in
  recipes but never defaulted anywhere, so `make simulate` ran its own first
  flag as the command. `CC`/`CXX`/`AR` are genuine make built-ins and the
  Quartus device variables are deliberately undefaulted project facts, so the
  sweep distinguished three real cases from ten false ones.

- 2026-08-18 — `altera_remote_update` is unlicensed on Quartus Prime Lite
  22.1std and usable, probed before designing around it rather than after.
  `probe-rsu/` — a Nios V driving `altera_avalon_remote_update_controller` on
  the 10CL055 — produced a 1,888,297-byte `.sof` with zero licence warnings, at
  6,634 logic elements (12%) and 267,072 memory bits (11%). The artefact was
  checked for directly; the exit status is not evidence, as Nios V/m taught.
- 2026-08-18 — The remote update controller exposes an Avalon-MM slave
  (`avl_csr`), so the processor drives it directly. That settles the question
  the first assessment left open.
- 2026-08-18 — **Writing the EPCQ16 needs custom RTL.** `altera_asmi_parallel`
  is the only path from fabric to the active-serial configuration device on this
  family, and it declares no Platform Designer interfaces at all — it is a
  legacy megafunction with a raw port list, not an Avalon component. An
  Avalon-MM wrapper around it is therefore a work item the flash map depends on,
  not an integration detail. The remote update controller does not help here: it
  selects which page the device boots from, it does not write flash.

- 2026-08-18 — The ISA lives at the project root as `ISA.md` rather than as an
  Org document, against the repo's Org convention. It is a tool-consumed
  artefact with a locked format spec that hooks parse and mirror; that is the
  same exception class as a `CLAUDE.md`. Every document this project authors
  for humans stays Org.
- 2026-08-18 — The flash topology is re-founded rather than ported. The Arty
  keeps golden, update and state in one bootable 16 MB device; here only the
  2 MB EPCQ16 boots, so it holds both configuration images and the state, while
  the 16 MB IS25LP128F takes the staged download. This is safer than the Arty
  arrangement rather than merely different: nothing the download touches can
  prevent the board configuring.
- 2026-08-18 — LiteEth MAC-only over a descriptor-DMA MAC, decided on the bus.
  The Nios V/m's managers are AXI4 and Platform Designer adapts AXI to Avalon
  automatically, so an AXI-Lite peripheral attaches with no hand-written bridge;
  a Wishbone DMA master would have needed one in the hardest direction, where a
  subtle error shows up as rare corruption under load.
- 2026-08-18 — LiteEth's hardware UDP core was deliberately refused. Taking it
  would delete lwIP, and with it `tftp_client.c`, `ctrl_channel.c` and the
  meaning of every fault row that targets the software stack.

- 2026-08-18 — The unconditional recovery path is JTAG plus the serial flash
  loader, and it needs no jumper. `make cfgmem` builds a `.jic` and `make flash`
  writes it through the FPGA acting as a bridge to the EPCQ16; the write is
  independent of anything already on the device, so a blank or corrupt
  configuration device is not a state the board can be stuck in. This is the
  equivalent of the Arty's JP4-to-JTAG and it is cheaper: JTAG configuration
  overrides the AS mode MSEL strap, so nothing has to be moved to reach it.
  `FLASH_DEVICE := EPCQ16` and `FLASH_COMPRESSION := on` are now set in
  `updater/project.mk`; the framework already carried both as commented
  examples, so nothing was mirrored back into `mk/`.
- 2026-08-18 — The wrapper reads the JEDEC device ID, not the silicon ID, and
  the console says otherwise. `altera_asmi_parallel` exposes two different
  identification commands — `read_rdid`, which is opcode 0x9F, and `read_sid`,
  which is the Altera silicon ID — and `build_system.tcl` enables only
  `gui_read_rdid`. `idprobe` issues that command and prints the result under the
  label `silicon id:`, so the one number the design reports about the
  configuration device is labelled as a register it never read.


- 2026-08-18 — In `quartus_pgm`, `R` is erase and `E` is examine. `-o "IE;..."`
  is rejected as an illegal option string rather than doing nothing quietly,
  which is the good failure — but the letter that erases a configuration device
  is not the one the word starts with. Erase plus blank-check in one pass is
  `-o "IRB;<file>.jic"`. `mk/` has no erase target; the fault campaign will need
  one, since injecting a corrupt configuration device is a row in it.

- 2026-08-18 — ISC-22 has a tension in it worth naming before the audit runs.
  `mk/README.md` records that the configuration-memory path was proven on a
  Cyclone 10 LP 10CL055 and an EPCQ16, which is a device family and a part
  number inside the framework — and the Principles require a claim to carry the
  device it was proven on. Both rules are right. The reading taken here is that
  provenance for a proof claim is not the thing ISC-22 forbids: what it forbids
  is the framework *depending* on a device, and a sentence saying where a
  measurement came from creates no dependency. The audit checks behaviour, not
  the word list.

- 2026-08-18 — The ASMI engine's contract is not what its port names suggest,
  and every part of it that the wrapper had guessed was wrong. `wren` is a level
  the engine samples when it latches the page buffer, the write and the erase —
  pulsed for one cycle it enables nothing, so the wrapper as first built could
  not write or erase at all. `read` is sampled only on a cycle where `rden` is
  high. `data_valid` is a level held for the whole operation rather than a pulse
  per byte, and dropping `rden` ENDS a read rather than pausing it. All four
  were read out of the generated netlist and then confirmed on hardware.
- 2026-08-18 — The engine's continuous read cannot be flow-controlled from
  software: it produces bytes faster than a polling loop collects them and
  offers no pause. The wrapper therefore reads one byte per operation and
  advances its own address, so a caller reads a run at one command each. This
  is slower per byte — a full command and address per byte — and it is the only
  shape that is correct for a software consumer. A fabric consumer fast enough
  to keep up could use the continuous read instead.
- 2026-08-18 — Platform Designer copies a component's HDL into the generated
  tree when it generates, so editing that HDL leaves the `.qip` up to date and
  the design synthesises the stale copy. Two hardware sessions were spent
  debugging a wrapper that was not the wrapper on the board. `mk` now takes a
  `QSYS_DEPS` list, defaulted to the `_hw.tcl` files under the search path,
  and the project names `rtl/asmi_avalon.vhd` in it.
- 2026-08-18 — The erase unit is 64 KiB, measured by writing markers across
  0x100000..0x118000, erasing one sector, and reading back which markers
  survived. The writable window is fifteen whole erase units with both ends on
  a boundary, so a slot in it updates without disturbing its neighbours.

- 2026-08-18 — The remote update controller does nothing useful as instantiated
  by default. `m_support_write_config_check` is false on both the controller
  and the core, which leaves no write path between them: every register reads
  zero and that is indistinguishable from a dead bus. `read_source` must also
  be connected controller-to-core, which the vendor's composed IP does for
  Cyclone IV and Cyclone 10 LP only. Both are now set in `build_system.tcl`.
- 2026-08-18 — A parameter written to the controller reads back on read source
  3, not source 0. Each register spans four word addresses and the low two bits
  select the source. Established with two registers rather than one so it is a
  property of the interface: the boot address wrote and returned `0x123400`,
  and the watchdog timeout returned `0xcde` of `0xabcde` because that field is
  twelve bits.
- 2026-08-18 — The `.qsys` was a checked-in file that nothing rebuilt, while
  `build_system.tcl` was the thing being edited. Three hardware runs were spent
  on a system that did not contain the changes under test. `mk` now takes
  `QSYS_<system>_SCRIPT` so the script is the source of record. This is the
  same defect as the stale component copy, one level up, and both were found
  the same way: the board behaving as though the edit had not happened.
- 2026-08-18 — `qsys-script` continues past errors and saves anyway. The failed
  run left a system missing exactly the seventeen connections it could not
  resolve, and the next build reported those as design warnings. The wrapper
  now builds in a temporary directory and only replaces the real file on
  success.

- 2026-08-18 — The writable window excludes the boot-state sector, which the
  arbiter has to write. `WRITE_FLOOR..WRITE_CEIL` is `0x100000..0x1F0000`, and
  the flash map puts boot state in the last 64 KiB — `0x1F0000..0x200000` —
  which the wrapper refuses. Golden being unwritable is the invariant; dividing
  the writable area further is not, and the boot state is written by the
  arbiter and the updater by design. The window's ceiling moves to the end of
  the device when the boot-state work starts, and the erase unit is what makes
  that safe: 0x1F0000 is a unit boundary, so the boot state occupies exactly
  one unit and updating it disturbs nothing.

- 2026-08-18 — The writable window now reaches the end of the device,
  `0x100000..0x200000`. The boot state has to be writable by the arbiter and it
  sits in the last erase unit, which the old ceiling excluded. Golden being
  unwritable is the invariant; sub-dividing the writable area was not one, and
  the 64 KiB erase unit makes the split clean because `0x1F0000` is a unit
  boundary.
- 2026-08-18 — The record is serialised byte by byte rather than cast from a
  struct. It is an interface between a writer and a reader that may be built by
  different compilers at different times, so a compiler's opinion about padding
  and alignment is not part of it.
- 2026-08-18 — An erased sector is reported as "no record has ever been
  written", not as corruption. It is the factory-fresh case and it is normal on
  a new board; calling it damage would send someone looking for a fault that is
  not there. The format number is checked after the CRC for the same reason —
  a damaged record should be reported as damaged rather than as a format this
  build does not know.
- 2026-08-18 — Flash access moved into its own module. It makes the chokepoint
  a fact about the program rather than a habit: one file reaches the device,
  and a grep over everything else is what shows it stays that way.

- 2026-08-18 — Attempts are counted before the handover, not after. Nothing
  after the reconfiguration is guaranteed to run again, so a counter
  incremented on the way back counts nothing and an image that hangs is retried
  forever. Golden increments and writes the record first; the application image
  clearing the counter when it comes up is the only evidence a handover worked.
- 2026-08-18 — The record grew a `reason` field and the format went to 2. The
  reset that carries out a fallback destroys anything printed before it, so the
  reason has to be in flash for the next image to report it. Format 1's
  reserved byte is where it sits, which is why this is a format bump rather
  than a reinterpretation — and it made the previous-format degradation path
  testable with a real previous format instead of a hypothetical one.
- 2026-08-18 — The bit meaning "this is the application image" is not
  confirmed. Confirming it needs a board that has booted from the application
  page and none has. Rather than assert an encoding, the mode register is
  printed at all four read sources at every start, so the two cases can be
  compared when the first real handover happens. On a JTAG-configured board it
  reads all zeros.

- 2026-08-18 — The reconfiguration trigger works. Writing the boot address and
  then the control register at offset 0x74 restarts configuration: the JTAG
  UART dropped mid-sentence with `JTAG connection interrupted!`, and the board
  came back running from flash with nothing reprogrammed. That is the whole
  mechanism ISC-6 needs; what it does not yet have is an image in the
  application page to point it at.
- 2026-08-18 — The mode register does not distinguish the cases it was being
  asked about. Read at all four sources it is `000000 000000 000000 000000`
  both on a JTAG-configured board and on one that has just configured itself
  from flash at page 0. So `arbiter_is_application_image()` currently answers
  "no" always, and the source of the role is an open question rather than a
  settled one. ISC-7's claim is about where the question is asked and how it is
  phrased, and that still holds — but the answer underneath it is not yet
  trustworthy, and the comparison that would settle it needs a board booted
  from the application page.
- 2026-08-18 — A setting baked into an artefact is a build input. Editing a
  preprocessor define in `project.mk` left the program up to date and the
  change simply did not happen, so `mk` now makes `project.mk` a prerequisite
  of every application. Third instance today of the same class: an edit that
  did not reach the thing being tested.
  The first fix for it also carried a defect of the same shape. A guard that
  discarded the build directory when the defines changed was written with shell
  variables inside a rule that is expanded twice, so `$$want` reached the shell
  as `$w` followed by `ant`: it wrote a file called `tamp` in the project root
  and never once took the branch it was guarding. That it appeared to work is
  what makes it worth recording — the defines were taking effect the whole
  time, through the prerequisite, and the guard was inert. It has been removed
  rather than repaired, and the claim it was written to justify — that a CMake
  cache ignores newly passed flags — was simply false.

- 2026-08-18 — The console link carries binary unchanged. NUL, LF, CR, SUB,
  EOT, ESC, 0x7F, 0x80 and 0xFF all arrived exactly as sent, so an image can go
  over it raw and no base64 or hex encoding is needed. That was worth measuring
  before building anything on top of it.
- 2026-08-18 — A loader receives an image over the console and programs it into
  the application slot: magic, length, CRC-32, then the bytes, erasing each
  unit as it is first reached and reading the whole slot back afterwards. It is
  explicitly not the update pipeline — the pipeline stages a download on a
  device that plays no part in booting and verifies it there before touching
  the configuration device. This writes straight to the destination and checks
  after. It is a way to put an image somewhere, not a way to install one safely.
- 2026-08-18 — Committing is separate from writing and comes last. Until the
  image has been read back and found whole, the boot-state record keeps
  pointing at what still works.
- 2026-08-18 — The CRC-32 the host needs comes from gzip, whose trailer is the
  CRC-32 of the uncompressed data followed by its length. It is the only
  CRC-32/IEEE that base tools produce, and it was checked against a known value
  before being trusted: `hello world` gives `0d4a1185`.
- 2026-08-18 — The transfer runs at roughly 600 bytes a second, so a
  configuration image takes about eighteen minutes. That is usable for a
  one-off and poor for a fault campaign that injects images repeatedly.
  Reading the JTAG UART's data register directly rather than through the C
  library was tried and is NOT established as an improvement: the run that
  would have measured it was built from a source file that failed to compile,
  and the follow-up measurements were spoiled by pipe buffering rather than by
  anything on the board. The change is in place, unmeasured, and the honest
  next step is one clean measurement rather than another change.

- 2026-08-18 — The image is in the slot and the handover does not reach it. The
  loader put 639,356 verified bytes at 0x100000 and committed the record; the
  recovery image then read that record, counted the attempt and triggered a
  reconfiguration — and the board came back running the factory page. Two
  readings of the boot-address register were tried, the slot's byte address and
  that address shifted down by a page, and both land on factory. So the trigger
  works and the destination does not, and guessing at the register's units is
  not going to settle which.
  The next probe is different in kind: the state that says whether the device
  attempted the application page and fell back lives in the controller's own
  registers, and reading it means the image that runs *after* the fallback has
  to print it. That image is the one in flash, so this costs a golden reflash
  rather than another JTAG-programmed guess. A plain compressed bitstream may
  also simply not be what the configuration logic will boot from a non-zero
  address, which the same registers would show.

- 2026-08-19 — The boot address register counts 32-bit words, not bytes. The
  controller's previous-state readings gave it away: every value written came
  back at four times its size. Writing the slot's byte address 0x100000 aimed
  the device at 0x400000, past the end of a two-megabyte device, which is why
  the first handovers landed back on the factory image. Writing 0x040000 makes
  the controller report 0x100000 as the address it came through. Established
  from the device rather than from a document, and the conversion now lives in
  the one function that starts a reconfiguration.
- 2026-08-19 — Aimed correctly, the device still will not configure from the
  slot. The trigger-condition register reads the same after a correctly-aimed
  attempt as after a mis-aimed one, and the board falls back to factory either
  way. So the remaining obstacle is not the address: a raw compressed bitstream
  is not what the configuration logic will boot from a non-zero page. The ICD
  recorded the opposite early on — that a field update writes raw compressed
  bitstream bytes and never produces a .jic — and that was an assumption, never
  a measurement.
  This puts the `.cof` route back on the table on evidence rather than as a
  shortcut: the application image needs the structure the remote-update flow
  produces, and nothing in the install or the vendor material provides an
  example of one.

- 2026-08-19 — The device is now built in remote update mode. Quartus carries
  the option under a Stratix III name, `STRATIXIII_UPDATE_MODE`, defaulting to
  `Standard`, and it changes the image's option bits — visible as two changed
  bytes in the header. It did not change the outcome: the controller reports
  coming through 0x100000 either way, and the board still falls back to the
  factory image. So the boot address was already being honoured once its units
  were right, and standard-versus-remote was not the obstacle.
- 2026-08-19 — Two hypotheses for the failed handover are now eliminated: the
  boot address units, which were real and fixed, and the device's update mode,
  which was not. What remains is the format of the image in the slot. The
  raw programming data a conversion emits — the `.rpd` — differs from the raw
  bitstream in exactly five bytes, all in the option-bit header, which is where
  a difference between "an image at address zero" and "an image at a page"
  would live.
  The vendor route settles this without further guessing. A `.cof` conversion
  file produces one configuration image containing a factory image and an
  application image at a chosen page, in whatever internal form the device
  requires. That gives two things at once: an application image known to be
  bootable, and a copy of the bytes it consists of — which the loader can then
  write over the field path, so the `.cof` is a one-time source of truth rather
  than a dependency of the design.

- 2026-08-19 — A two-image configuration file marks its pages, and that is what
  no hand-built image could reproduce. The `.cof` gives each page a flag — 1
  for the factory image, 2 for the application image — and the difference is
  visible in the images' option-bit headers, which differ across all four
  variants that have now been built. Every handover attempted so far wrote a
  single-image header into the application slot, which is why the device kept
  refusing it and falling back. The `.cof` is committed, so this is the last
  time the GUI is needed.
- 2026-08-19 — The `.rpd` is the configuration device's contents literally:
  1,689,318 bytes with the gap between images filled with 0xFF. The
  application page is bytes 0x100000..0x19C6E5 of it, 640,742 bytes, extracted
  to `images/application_page.bin`. That extract — not a `.rbf` — is what the
  loader has to write over the field path.

- 2026-08-19 — A correctly-formed application page is necessary and not
  sufficient. The page cut out of the two-image `.rpd` was written over the
  field path — 640,742 bytes, checksum matched, read back identical — and the
  handover still falls back. The controller reports aiming at 0x100000 and the
  same refusal as before. What is left is the factory image: the one in flash
  is a single-image build whose option-bit header differs from the two-image
  factory page by one byte, and the pages are marked as a pair. Writing page 0
  correctly needs a `.jic`, because the wrapper refuses writes below the window
  by design and that is the whole point of the window.

- 2026-08-19 — The vendor's own two-image layout does not boot on this board.
  `quartus_cpf` refuses to build a remote-update `.jic` unless the factory page
  starts at 0x20 — its words: "Remote update mode must have a factory
  configuration page (Page 0) and the page address must start at 0x20." Built
  that way and written with CRC verification, the device will not configure
  from it: after a power cycle the chain enumerates and there is no JTAG UART,
  which is the unconfigured signature. The first 32 bytes are left as 0xFF, so
  nothing is written into the space the rule reserves.
  A single image at 0x000000 boots on this board every time. So the device is
  reading from address zero and is not honouring the remote-update arrangement,
  which points at whether it is in that mode at all rather than at the file.
  MSEL is strapped 0010, annotated on the schematic as "AS, Standard POR", and
  whether this family needs a different strap for remote update is now the open
  question — it is a hardware fact about the board, not a setting.
  Confirmed as a controlled comparison rather than two separate observations:
  the two layouts were written and power-cycled back to back, same board and
  same session, and only the layout differed. The two-image one leaves the
  device unconfigured; the single image boots and runs.
  Three causes have been proposed for this one symptom and the first two were
  wrong; this is recorded as the state of the evidence, not as the answer.
- 2026-08-19 — The `.jic` conversion setup is committed. It carries the element
  that could not be guessed, `<flash_loader_device>`, so both file types can be
  regenerated from the command line and the GUI is not needed again.

- 2026-08-19 — Three documented facts settle what the evening was guessing at.
  The FPGA always configures from flash address zero, so the factory image
  belongs at 0x000000 and nowhere else — which is why the layout with the
  factory page at 0x20 left the device unconfigured, and it means Quartus's
  0x20 rule for a `.jic` describes a different arrangement than this device
  boots. The boot address is written as a byte address with the low two bits
  clear and reads back shifted up by two. A device falls back to the factory
  image when the application image's magic words are missing or its CRC fails,
  which is exactly what a wrong-format image in the slot produces.
  MSEL is not implicated: Active Serial is the only scheme this family supports
  for remote system upgrade, and the board is already strapped for it. No board
  rework is needed, and that hypothesis is dead.

- 2026-08-19 — With the application page correct and the boot address written
  as a byte address, the handover still does not land — but the controller's
  trigger-condition register reads differently for the first time. Every
  earlier attempt left `0x08` in it; this one leaves `0x04`. The boot-address
  source reads `0x400000`, which under the now-known rule means the device was
  aimed at `0x100000` — correctly. So something about this attempt differed
  from all the previous ones, and the register that reports why is the one that
  changed.
  What that value means is not established. The register indices were derived
  from the generated controller's own decode, and the meaning of the bits
  within them was not — reading `0x08` as a configuration error earlier was a
  guess and is withdrawn. Settling this needs the IP's register documentation
  rather than another attempt, and that is where the next session starts.

- 2026-08-19 — The handover sequence is three parameter writes then the
  trigger, and the watchdog is the trap in it. It is enabled after a
  reconfiguration whether or not anyone asked, so an application image that
  does not kick it is reverted to the factory image within seconds — which is
  indistinguishable from an image the device refused. `arbiter_reconfigure`
  now disables the watchdog and sets early CONF_DONE before writing the boot
  address. The register dump had been showing the watchdog enable set the whole
  time and it was read past.
  It did not fix the handover. What it did was move the failure again: the
  trigger-condition register now reports nSTATUS asserted where the previous
  attempt reported a CRC error.
- 2026-08-19 — The trigger-condition bits are decoded from documentation rather
  than inferred: bit 2 nSTATUS asserted, bit 3 CRC error during application
  configuration, bit 4 watchdog timeout. The earlier guess that `0x08` meant a
  CRC error turns out to have been right; withdrawing it as unfounded was still
  the correct call, because at the time it was a guess dressed as a reading.
  Also settled: for Cyclone 10 LP the boot address is NOT divided by four — the
  vendor's own application note flags the division as something older parts
  needed and this family does not.

- 2026-08-19 — The field path was writing every configuration byte in the wrong
  bit order. A Quartus Examine capture after the loader matched
  `bit_reverse_each_byte(application_page.bin)` over all 640,742 bytes, while a
  second capture after a CRC-verified JTAG write matched
  `application_page.bin` exactly. ASMI readback had hidden the defect because
  the same byte interface was used for writing and checking. The loader now
  reverses each image byte before the ASMI write and reverses readback before
  calculating the image CRC. Boot-state data is unchanged; this conversion is
  specific to configuration images.
- 2026-08-19 — Register 0 source 0 is the current configuration mode. On the
  first successful application boot, sources 0, 1 and 2 read `0x1`, while
  source 3 read zero. The arbiter had used source 3 because writable parameters
  return there, so the application called itself golden and handed over again.
  Reading source 0 makes the application report its role and remain running.
- 2026-08-19 — ISC-6 is closed on the complete field path. The corrected loader
  received 641,456 bytes, verified the transfer CRC, verified the full flash
  readback, and committed the application record. Recovery then triggered a
  handover to `0x100000`; the JTAG UART disconnected and reconnected to
  `running the field-updatable image`, current mode changed from `0x0` to
  `0x1`, and the application remained running.
- 2026-08-19 — Boot-address source-3 readback has an application-mode caveat.
  Recovery wrote `0x100000` and read `0x100000`; after booting the application,
  the same write read back as `0x100400`. It did not affect ISC-6 because the
  application correctly identifies its role and does not reconfigure again.
  The extra `0x400` is open and source 3 is not treated as a universal write
  acknowledgement until it is explained.

- 2026-08-19: The LiteEth MAC is now a Platform Designer component, not a
  top-level sidecar. Its generated AXI-Lite port is 32 bits wide but its local
  map is 256 KiB, so a VHDL wrapper exposes an 18-bit address to Platform
  Designer and zero-extends it into the untouched generated core. The Nios V
  reaches it at `0x100000..0x13FFFF`, and Platform Designer generated the AXI4
  manager to AXI-Lite slave adapter. The MAC interrupt is platform IRQ 1.
- 2026-08-19: The KSZ8081 receive pins are also its reset-time straps, and the
  board does not provide a complete passive strap network. The wrapper holds
  the PHY in reset for 100 ms, drives the same address-0, full-duplex, normal
  MII settings as the vendor RefKit, then releases the pins for MII use. This is
  part of the MAC integration because leaving those pins as plain inputs makes
  PHY startup depend on floating strap values.
- 2026-08-19: LiteEth's generated SDC only resolves when the MAC is the project
  top level. Nested under Platform Designer, all three clock references were
  empty and the first fit left both MII clocks unconstrained. The project SDC
  now creates the two 25 MHz MII clocks at the physical ports, keeps the
  generated CDC exceptions, and applies the KSZ8081's 100BASE-TX I/O timing.
  Static strap, MDIO, JTAG and configuration-block paths are identified
  explicitly. The final report has zero unconstrained paths.
- 2026-08-19: ISC-9 is closed by a full `make sta` on the integrated updater.
  The 10CL055 fit uses 9,134 logic elements, 4,755 registers and 607,312 memory
  bits. Worst setup slack is 8.411 ns and worst hold slack is 0.053 ns across
  the reported corners. The assembler produced `updater.sof` with no Nios V
  licensing warnings. This closes structural integration, fit and timing; PHY
  management and packets remain ISC-10 and ISC-11.

- 2026-08-19: Clause 22 MDIO now reaches the KSZ8081 through LiteEth's
  bit-banged management registers. Software confirms PHY identifiers
  `0x0022:0x1560`, clears power-down, isolation and loopback, enables
  auto-negotiation, and requests a restart. The basic status register is read
  twice because link status is latch-low.
- 2026-08-19: With a cable connected, the PHY reported `link down` immediately
  after the auto-negotiation restart and `link up` on the following reports.
  After physically removing the cable, three consecutive reports returned
  status `0x7849` and `link down`. Together with PHY IDs `0x0022:0x1560`, this
  closes ISC-10.
- 2026-08-19: The network stack is lwIP 2.1.3 in `NO_SYS` mode over a polling
  LiteEth SRAM-slot driver. The fixed demo endpoint is `192.168.1.50/24`, MAC
  `02:00:00:00:00:50`, with UDP echo on port 5001. `etharp_tmr()` is called
  explicitly every 5000 ms because no lwIP timeout thread exists.
- 2026-08-19: The complete updater and lwIP need 128 KiB of on-chip RAM. The
  optimized program occupies 114.66 KiB and leaves 11.14 KiB for stack and
  heap. The integrated design fits at 9,168 logic elements, 4,757 registers and
  1,131,600 memory bits; worst setup and hold slack are 8.567 ns and 0.104 ns,
  with zero unconstrained paths.
- 2026-08-19: LiteEth's packet SRAM is generated little-endian for the Nios V.
  The KSZ8081 operation-mode override is also normalized on every start: clear
  factory-test, NAND-tree and RMII override, then set MII override. Hardware had
  sampled `0x0021`; after writing `0x0001`, both MII clocks and packet traffic
  started while PHY identity and link remained valid.
- 2026-08-19: ISC-11 is closed from a cold FPGA configuration without a
  host-initiated ping. The host learned `192.168.1.50` as
  `02:00:00:00:00:50`, a 24-byte UDP datagram echoed in 59 ms, the board logged
  the echo, and its periodic report showed `etharp_tmr()` advancing from zero
  to 15 calls.
- 2026-08-19: The TFTP client keeps the Arty design's deliberately small RFC
  1350 subset: RRQ and octet mode, fixed 512-byte blocks, server-TID checking,
  duplicate acknowledgement, retransmission, zero-byte final blocks and a
  final-ACK dally. Its destination is now a per-block callback rather than a
  whole-file RAM buffer because the published multi-megabyte image cannot fit
  in on-chip memory.
- 2026-08-19: Receive polling and the ARP timer have one owner in `net_pump.c`.
  UDP echo and blocking TFTP waits both use that same pump, so one loop cannot
  consume time while starving the other or create a second ARP schedule.
- 2026-08-19: ISC-12 is closed on hardware against tftp-hpa at
  `192.168.1.215`. A 768-byte fixture proved a short final DATA block and a
  1024-byte fixture proved the required zero-byte terminal block. The board
  then streamed the 117-byte `update.sha` manifest and 4,297,288-byte
  `update.bin`; its CRC-32 values (`542f9db1` and `df0b6a46`) matched the host.
  The acceptance sink only counted and checksummed data and issued no flash
  writes. The TFTP-enabled program occupies 119.05 KiB and leaves 6912 bytes
  for stack and heap; the full design still fits and meets timing.
- 2026-08-19: Manifest format 1 remains the Arty contract: a named format line,
  then one each of `sha256`, decimal `length` and hexadecimal `version`.
  Unknown, duplicate, missing and malformed keys are refused rather than
  ignored. Force is absent from the parser and changes only the downgrade
  policy; it cannot weaken any integrity check.
- 2026-08-19: Boot-state format 3 adds the manifest's `installed_version` claim
  at offset 8 and moves CRC-32 to offset 12 over bytes 0..11. Valid formats 1
  and 2 are recognized through their old CRC at offset 8, reported as previous
  format and degraded. Hardware observed an existing format-2 record take that
  exact migration path and rewrite as format 3 with installed version zero.
- 2026-08-19: ISC-13 is closed on hardware. The board fetched and parsed the
  published manifest as length 4,297,288, version `0x00020001`, digest
  `4c...92`. Against installed `0x00020002` it refused the candidate, accepted
  it only with force, and against matching installed `0x00020001` classified it
  as identical. That classification is only a candidate for skipping; ISC-15
  still requires the slot digest to agree before a real update may skip.
- 2026-08-19: On-chip RAM is now 192 KiB to leave room for SHA-256 and the
  staging driver. The 122.16 KiB program leaves 67.63 KiB for stack and heap.
  The design fits at 9,227 logic elements, 4,758 registers and 1,655,888 memory
  bits; worst setup and hold slack are 9.308 ns and 0.131 ns, with zero
  unconstrained paths.
- 2026-08-19: SHA-256 is the Arty implementation ported to fixed-width standard
  C types. It is streaming, allocation-free and independent of TFTP block
  boundaries. Host tests cover the empty, `abc`, 56-byte padding-boundary and
  chunk-independence cases; the `abc` known-answer test also runs on the Nios V
  before an image is trusted.
- 2026-08-19: The pre-write verifier uses the manifest length as both TFTP's
  hard ceiling and the exact required final count, then compares all 32 digest
  bytes. It has no flash dependency and no force argument. Force remains a
  version-policy override only.
- 2026-08-19: Network acceptance builds set `ARBITER_PROBE=0`. The already
  proven handover, flash-write self-test and automatic record staging no longer
  run while unrelated network criteria are under observation. This prevents
  both surprise reconfigurations and unrelated flash wear; those destructive
  checks remain available explicitly with `ARBITER_PROBE=1`.
- 2026-08-19: ISC-14 is closed on hardware. The Nios V streamed and verified
  all 4,297,288 bytes of `update.bin` against manifest SHA-256
  `4c86e2b4...f4205292`. A one-bit expected-digest corruption was refused. A
  768-byte file declared as 769 bytes was refused as short. Across both aborts,
  a 16-byte EPCQ sentinel and monotonic ASMI erase/write attempt counters were
  unchanged. The SHA-enabled program occupies 124.05 KiB and leaves 65.75 KiB
  for stack and heap; fit and timing remain unchanged.
- 2026-08-19: The updater now has two independent active-high heartbeats. Nios
  V toggles PCB D16 (C17/LED_PB4) through bit 11 of a 12-bit PIO at `0x00091200`
  every 12,500,000 counts of the memory-mapped `mtime` counter while
  cooperative polling remains alive.
  Top-level RTL drives PCB D17 (D18/LED_PB5) from bit 23 of a free-running 25
  MHz counter, giving a 0.671 s full cycle that does not depend on the processor
  or its reset. The PIO holds all other user LEDs low rather than leaving them
  as dimly lit tri-stated inputs.
- 2026-08-19: Acceptance-only network and arbiter probes are disabled in the
  normal build (`TFTP_PROBE=0`, `ARBITER_PROBE=0`). The board no longer starts a
  multi-megabyte transfer or stages a handover merely because it booted; the
  UDP service and both heartbeats remain active.
- 2026-08-19: Hardware validation observed D16 blinking at approximately 1 Hz
  while D17 continued independently at approximately 1.5 Hz. A static `0xFFF`
  PIO diagnostic first proved all twelve software LED paths and PIO read-back
  reported zero mismatches. The initial heartbeat later froze because repeated
  stdio filled the detached JTAG-UART queues; `O_NONBLOCK` and closing stdout
  did not provide a sufficient Newlib contract. Normal builds now set
  `CONSOLE_DIAGNOSTICS=0`, resolving `printf`, `puts`, `putchar` and `fputs` to
  application-level no-ops before the JTAG-UART-backed Newlib objects can be
  called. The fitter places D16 at C17 and D17 at D18. The final design fits at
  9,331 logic elements, 4,861 registers and 1,655,888 memory bits. Worst setup
  and hold slack are 8.277 ns and 0.079 ns, with no unconstrained paths. The
  normal 64.42 KiB program leaves 125.73 KiB for stack and heap.

## Learning

- conjectured: the only way to put the page-aware POF's exact bytes into the
  EPCQ16 through JTAG was a custom manufacturing programmer, because
  `quartus_cpf` rejects POF and RPD inputs when the output is JIC.
  refuted by: Quartus's supported JIC `hex_block` path. Converting the POF to
  Intel HEX and using that as raw JIC data generated successfully, programmed
  with CRC verification, and independently examined back byte-for-byte across
  both configuration regions.
  learned: the `0x20` restriction belongs to SOF-page conversion inside the JIC
  builder, not to JTAG indirect programming. Wrapping the already page-aware
  POF contents as data preserves factory address zero and the application page
  flags without hand-editing any generated artifact.
  criterion now: factory deployment is built by `make cfgmem` as SOFs →
  page-aware POF → Intel HEX → raw-data JIC, then passes programming verification,
  independent Examine, physical cold boot, and both handover directions.

- conjectured: F5 and F10 could be marked PASS once their interrupted flash
  state was recovered through the board's unconditional JTAG path.
  refuted by: both row contracts require the factory image to start
  autonomously after power returns. In each physical test the JTAG chain
  enumerated but no user JTAG hub or control channel existed; recovery software
  ran only after the factory SOF was configured over JTAG.
  learned: two independent properties were under test. The durable update logic
  survived both mid-command application writes and an erased boot-state record;
  the remote-layout JIC did not satisfy autonomous cold recovery. Passing the
  first does not pass the second.
  criterion now: F5 and F10 retain FAIL for autonomous boot while separately
  recording the directly observed JTAG recovery, normal retry and application
  restoration. ISC-19/25 close because every outcome is observed and documented,
  not because every row passed.

- conjectured: assigning a custom two-page file to `FLASH_IMAGE` made
  `make flash` preserve that file.
  refuted by: the flash log showed `cfgmem` rebuilding `images/recovery.jic`
  from the current single recovery SOF immediately after the two-page COF had
  generated it. Programming then CRC-verified the wrong artifact.
  learned: a custom output path is not a custom conversion recipe. The generic
  Quartus flow needs the COF and every SOF it names as explicit inputs.
  criterion now: `FLASH_COF` and `FLASH_COF_DEPS` select the two-page conversion;
  `make cfgmem` reports `Building jic image from images/two_image_jic.cof`,
  removes stale output first and rejects a COF that does not recreate
  `FLASH_IMAGE`.

- conjectured: the equal-version digest path also recovered F11 after a newer
  application page was fully programmed but power failed before its record
  commit.
  refuted by: the first physical F11 interruption booted golden with version
  `0x00020007`, then plain `UPDATE` for `0x00020008` performed a complete staging
  and EPCQ rewrite (`cfg_erase=14`, `cfg_write=2966`, `stg_erase=21`,
  `stg_write=2964`). Source inspection showed reconciliation was unreachable
  because the durable version was necessarily older than the interrupted
  manifest.
  learned: the golden slot selection is itself the durable interrupted-commit
  marker. A valid application page must be hashed against the candidate whenever
  the record points to golden, not only when versions compare equal.
  criterion now: with a distinct page read-back verified and physical power cut
  before commit, cold recovery preserves the old golden record; one plain
  `UPDATE` performs exactly one state erase/write and no staging or application
  write, then `SWITCH` reaches the application. Observed for `0x0002000A`.

- conjectured: moving `arbiter_decide()` out of the probe gate was sufficient
  to make the normal image-hang policy real.
  refuted by: the healthy application control, twice. At watchdog count `0x100`
  a good image timed out before reaching the decision because PHY/network startup
  came first. Moving acceptance ahead of the network let it run at count `0x800`,
  but a one-shot timer reset still returned it to recovery after about thirty
  seconds; attempts climbed 0 to 3 under repeated `STATUS`.
  learned: the remote-update watchdog is a continuous health contract, not a
  boot latch. Its enable belongs to the running configuration and cannot be
  cancelled by writing the next configuration's update register. A healthy
  application has to reset the live timer for as long as it runs, and boot
  acceptance must precede every optional subsystem, especially the network.
  criterion now: the application resets the watchdog in the cooperative inner
  loop and reports a monotonic `wdt_kick` count. The field-installed page stayed
  in application mode for two minutes with kicks 81 to 916, attempts zero and no
  recovery transition; the deliberately hanging page still reached durable
  `reason=ATTEMPTS` under a normal recovery build.

- conjectured: `ARBITER_PROBE=0` disabled only destructive bring-up checks, so
  the attempt policy already proven with the probe remained active in normal
  firmware.
  refuted by: F6 on the normal factory image. The configuration hardware rejected
  a manifest-consistent page whose option header was zeroed and returned to
  recovery, but the record stayed `slot=APPLICATION attempts=0` for more than
  two minutes. Source inspection then found `arbiter_decide()` itself inside the
  `if (ARBITER_PROBE)` block.
  learned: the probe had become the only caller of the production decision it
  was supposed to observe. The previous ISC-8 evidence proved the algorithm
  under a probe build, not the shipped build.
  criterion now: ISC-8 is reopened and closes only when a normal build with
  destructive probes disabled autonomously counts failed handovers, settles in
  recovery, and reports the durable reason.

- conjectured: corrupting the published image while leaving its manifest alone
  would necessarily exercise F3.
  refuted by: the first campaign run. The manifest version equalled the
  installed version, the application slot still matched its digest, and the
  record was aimed at golden. `UPDATE` therefore never fetched the damaged
  server file; it correctly took the F11 commit-only path and moved only the
  boot-state erase/write counters.
  learned: a network-file injection is not an injection into a path the version
  and reconciliation gates can bypass. The fixture must force a fetch before
  its damaged bytes can test the network verifier.
  criterion now: F3 and F4 publish candidate version `0x00020005`, newer than
  installed `0x00020004`, and close only when the attached diagnostic console
  names the hash or exact-length failure while every effect counter stays still.

- conjectured: a second `UPDATE` arriving during an install was being accepted,
  so the concurrency fix had regressed.
  refuted by: dating the firmware rather than re-reading the code. The board was
  running the factory-page image flashed at 09:36; the concurrency fix and the
  flash counters both landed at 10:10, and the reply carried no counters at all
  — which places the build precisely. It was the old single-flag behaviour, on
  an image two generations behind the tree.
  learned: on a board that can boot from flash, "what is running" is a separate
  question from "what is committed", and the reply itself carries the answer
  when an interface has gained fields over time.
  criterion now: hardware evidence names which firmware produced it, and any
  claim about current behaviour is taken against a build loaded over JTAG rather
  than whatever is in the configuration device.

- conjectured: the control channel binding behind `if (link_up)` might leave a
  board that started with no cable unable to serve verbs when the cable returns.
  refuted by: the replug. The loop re-evaluates each pass, so the channel bound
  as soon as the link came up and answered without a reboot.
  learned: the gate is on the loop rather than on the boot, which is the
  difference between deferring a bind and never performing one. Worth checking
  rather than assuming, because the two read identically in the source.

- conjectured: the documentation sanity check would mostly be a matter of
  trimming over-long comments, since the repository sits at 10% comment density
  against the 40% that made the Arty demo unreadable.
  refuted by: reading the densest file. `sha256.h` was 80% comment, and the
  problem was not length — the block documented *the Arty's pipeline*, citing
  step numbers 4 to 7 and an `update_present` field that does not exist on this
  target. It had been carried across a port and never re-read.
  learned: a comment that is merely long is a style problem; a comment that
  describes a different system is a correctness problem, and density is what
  makes the second one easy to find. The grep for stale identifiers found it in
  one line — `update_present` appears nowhere else in the tree.
  criterion now: the documentation check greps for identifiers belonging to the
  system being ported *from*, not only for narrative style. `sha256.h` is now
  40% and says only what its callers need.

- conjectured: one `update_pending` flag was enough to keep a second install
  from being accepted while the first ran.
  refuted by: reading the pipeline's own behaviour rather than the flag. The
  pipeline calls `net_pump()` so the stack keeps running during an install —
  which is what lets `STATUS` answer throughout — and the flag was cleared
  *before* the run, so a verb arriving mid-install saw an idle channel, was
  answered `OK UPDATE started`, and queued a second full install.
  learned: pending and running are different states whenever the long operation
  services the transport that delivers the request. Collapsing them is only safe
  when the work is invisible to the network, which is exactly not the case here.
  criterion now: any verb whose handler defers work states what happens to a
  second arrival *during* the work, and the answer is verified against a live
  operation rather than reasoned about. Fixed and observed: `ERR UPDATE already
  running` and `ERR SWITCH an install is running`, both captured while the
  pipeline was hashing.

- conjectured: adding `BOOT_REASON_OPERATOR` was enough to make an
  operator-commanded return to recovery distinguishable from a failed handover.
  refuted by: the board. The record carried the new reason correctly and no
  interface reported it — `STATUS` did not carry the field and the boot banner
  prints slot, attempts and version but not reason. The distinction existed in
  flash and nowhere a person could see it.
  learned: a field added so that the system can answer a question has not been
  added until something answers the question.
  criterion now: a new record field ships with the interface that reports it, in
  the same change. `STATUS` now carries `reason=`, and `reason=OPERATOR` was read
  back after a reconfiguration and two reprogramming cycles.

- conjectured: the hold violation needed the clock side fixed — either fewer
  clock networks, or the launch register moved onto its loads' network.
  refuted by: both attempts. Removing the second global made hold fail at three
  corners instead of one. The register cannot be moved by assignment either:
  `get_nets *por_clk*` returns zero matches, so the net that would have to be
  addressed does not survive synthesis.
  learned: a hold violation is a statement about *data* being too fast, not
  about the clock being wrong, and the data on this path is a high-fanout reset
  — the one signal in the failing path that can be deliberately slowed without
  changing behaviour. Promoting `maccore_int_rst` to a global network closed it
  at every corner.
  criterion now: for a hold failure, ask first what can legitimately be made
  slower on the data side, before reaching for the clock tree. Two builds were
  spent on the clock before that question was asked.

- conjectured: the second global clock network inside the LiteEth MAC was
  gratuitous, so refusing the promotion would drop its 457 loads onto the parent
  `clk` network and remove the 1.018 ns skew that causes the hold violation.
  refuted by: the build. `set_instance_assignment -name GLOBAL_SIGNAL OFF` did
  exactly what it was asked — `u_mac|sys_clk` disappeared from the global signals
  table — and hold got worse at every corner, not better: 0.248 to `-0.214`,
  0.170 to `-0.293`, and `-0.061` to `-0.142`. One violated corner became three.
  learned: the duplicate global is load-bearing. Those 457 clock pins need a
  global network; denying them one puts them on local interconnect, whose skew
  is worse than the nanosecond between two global networks. The promotion is not
  the fitter being careless, it is the fitter making the better of two poor
  choices.
  criterion now: a fix for this violation has to give the two registers matched
  clock insertion delay, not fewer clock networks. The remaining candidates are
  collapsing `sys_clk` and `por_clk` into one net before synthesis sees them, or
  forcing the launch register onto the same network as its loads. Both are
  speculative; neither is worth spending against a violation whose consequence
  is a CSR error counter released one cycle early.
  Reverted. Accepted and documented rather than fixed.

- conjectured: the timing constraints were sound, so the fast-corner hold
  violation could be reasoned about without auditing them.
  refuted by: reading the whole SDC on the principal's prompt. `set_false_path`
  between clocks is directional, and the three statements cut only one direction
  each. The Setup and Hold Transfers tables confirmed the consequence: seven
  `eth_rx_clk`-to-`clk` and six `eth_tx_clk`-to-`clk` paths were being analysed
  as though those crossings were synchronous. They passed, which is worse than
  failing — both clocks are nominally 25 MHz, so the pass was arithmetic, not
  evidence. The generated `liteeth_mac.sdc` carries the identical gap and is not
  sourced by the build at all; `constraints/timing.sdc` is a hand translation of
  it with nothing to detect drift if the MAC is regenerated.
  learned: a constraint file is not audited by reading the lines a change
  touched. The three false-path lines were correct-looking and had been in place
  since ISC-9.
  criterion now: clock relationships are declared with `set_clock_groups
  -asynchronous`, and the Setup/Hold Transfers tables — not the SDC text — are
  the evidence that a crossing is actually cut.
  Fixed and verified: all six directions now report `false path`, and the
  `clk`-to-`clk` hold violation is unchanged at `-0.061 ns` / TNS `-1.269 ns`,
  which is the controlled result that separates the constraint defect from the
  clock-network skew. The constraints were wrong; they were not what made hold
  fail.

- conjectured: the board had wedged mid-boot because its FPGA configuration was
  stale, and reprogramming it with the same `.sof` is what brought it back.
  refuted by: a UDP echo used as a CPU-liveness probe, validated in both
  directions. With `CONSOLE_DIAGNOSTICS=1` and no `nios2-terminal` attached the
  board answered nothing; attaching the terminal made it answer immediately and
  the software heartbeat counter resumed from exactly where it had stopped. The
  configuration was never stale — the processor was blocked inside a JTAG UART
  write with a full FIFO and no reader.
  learned: the diagnostic console is a hard dependency on a host being attached,
  which is precisely what `project.mk` says it must never be. It also produces a
  distinctive physical signature, and the principal read it correctly from
  across the room: the software heartbeat freezes at whatever level it last
  wrote — D16 lit steady rather than dark — while the RTL heartbeat on D17 keeps
  blinking, because that one owes the processor nothing.
  criterion now: unattended liveness is a claim about the board with no host
  attached, so it closes on a host-side probe that needs no console — UDP echo —
  and never on console output, which cannot be evidence for the case where the
  console is absent. Confirmed: rebuilt with `CONSOLE_DIAGNOSTICS=0`, 20 of 20
  echoes answered over 100 s with the console detached throughout.

- conjectured: after reshaping the wrapper's conduits, all seventeen connected
  to the ASMI IP — the generation log listed twelve unconnected conduits and
  none of them was the wrapper's.
  refuted by: the same log, read further up: "Component type asmi_avalon is not
  in the library". The component had never been instantiated, so its conduits
  could not appear in a list of unconnected ones.
  learned: absence from a complaint list is not evidence of correctness — an
  object that was never created generates no complaints about it. This was
  reported to the principal as a result before it was checked.
  criterion now: a Platform Designer claim closes on the generated artefact —
  the top-level port list and the submodule count — never on which warnings did
  or did not appear.

- conjectured: `make TOOLCHAIN=ghdl` was verified working when ISC-13 was
  checked, because the build returned rc=0.
  refuted by: the first real simulation failed immediately with
  `/bin/sh: 1: -a: not found` — `$(GHDL)` had never been defined anywhere in the
  framework.
  learned: that rc=0 was vacuous. The tree it ran in excluded every VHDL source,
  so the analysis loop iterated over nothing and passed without invoking the
  tool once. A green result on an empty input set is the same class of false
  evidence as a grep that matches nothing.
  criterion now: ISC-13's probe must run a toolchain against sources that exist,
  and say how many files it analysed.

- conjectured: the uncompressed configuration image size measured on the
  bring-up design (1,861,195 bytes, 88% of the EPCQ16) was a property of that
  design, so a larger design would push it higher and the margin would shrink.
  refuted by: `probe-rsu`, a design more than three times the size, produced an
  uncompressed `.rbf` of exactly 1,861,195 bytes — byte-identical in length.
  learned: the uncompressed image is a fixed-length bitstream determined by the
  10CL055 itself, not by how much of it is used. Only the *compressed* size
  tracks design content: 542,750 bytes for the bring-up design against 581,764
  for this one, about 8.5 bytes per additional logic element.
  criterion now: ISC-1 is measured on compressed images only, and the margin is
  extrapolated from the compressed-size-versus-logic slope rather than from the
  uncompressed figure, which carries no information about the design.

- conjectured: the `0x15` the wrapper returns is the EPCQ16's catalogue silicon
  ID, and confirming it needed a datasheet that is not in the tree.
  refuted by: `quartus_pgm`, writing the same device through the serial flash
  loader on 2026-08-18, reported `Info (209018): Device 1 silicon ID is 0x14` —
  a different value, from a tool that was told the device is an EPCQ16 and then
  erased, programmed and CRC-verified 2 MiB of it successfully.
  learned: the two numbers are not in conflict because they are not the same
  register. The wrapper's path is `read_rdid`, opcode 0x9F, the JEDEC device
  identification; Quartus reports the Altera silicon ID, the `read_sid` command,
  which the system does not enable. The datasheet was never the missing piece —
  the missing piece was that the design reads one register and names the other.
  criterion now: ISC-26 is evidenced by the device answering through the full
  chain, which stands. The identity of the value is settled locally rather than
  from a datasheet, by enabling `gui_read_sid` and reading both registers in the
  same run, and the `silicon id:` label is corrected to name what is read.

- conjectured: the `silicon id:` label could be made honest by enabling
  `gui_read_sid` and reading both identification registers in the same run.
  refuted by: `altera_asmi_parallel_ui_settings.tcl` lists the devices that
  support the silicon-ID command as EPCS1, EPCS4, EPCS16 and EPCS64 — every one
  of them EPCS, none of them EPCQ — and the generated netlist for this system
  carries `PORT_READ_SID="PORT_UNUSED"` accordingly.
  learned: this device has no silicon-ID command to read. The JEDEC `read_rdid`
  is the only identification the IP offers here, so there is nothing to compare
  against and never was.
  criterion now: ISC-26 is evidenced by the device answering through the full
  chain, which stands. The label is corrected to `device id:` and the ICD
  records that the programmer's `0x14` is a different register read from the
  tool's own tables, not a disagreement.

- conjectured: the write path duplicated its first byte, since a read of the
  flash after an eight-byte write returned `de de ad be ef 01 23 45 67`.
  refuted by: fixing the read path alone. With reads corrected the same write
  produced `de ad be ef 01 23 45 67` at the addresses it was given, and a
  one-byte write landed as one byte.
  learned: the evidence for a broken write came entirely through a broken read.
  The single-byte reads that looked like the reliable measurement were reading
  through the same defect as the streaming ones — each started an operation,
  took the stale level as its byte, and never advanced. A probe used to
  cross-check another path has to be established as sound first, and this one
  was not.
  criterion now: ISC-28 requires a read-back that matches byte-for-byte, and
  the erase boundary to be located by a probe whose own passing case is shown.
- conjectured: the remote update registers reading zero meant the controller
  was unreachable or the read path was broken.
  refuted by: enabling `m_support_write_config_check` on both instances and
  connecting `write_param`, `data_in` and `read_source`, after which the boot
  address read back the value written. The bus was never at fault.
  learned: an IP whose default parameters disable its write path fails silently
  and symmetrically — reads return zero, writes are accepted, nothing errors.
  The control that separated the hypotheses was writing a second, unrelated
  register and finding it equally dead, which pointed at the instantiation
  rather than at the register.
  criterion now: ISC-5 is evidenced by a distinctive value written and read
  back, at the read source where it actually appears.
- conjectured: the remote update controller's mode register would say whether
  the running image is the factory one or the application one, so the arbiter
  could ask the hardware what it is.
  refuted by: reading it at all four sources on a board that had just
  reconfigured itself from flash. It is all zeros there, and all zeros on a
  JTAG-configured board — the two cases it most needs to separate.
  learned: the register as read carries nothing about the configuration source.
  Either a different parameter index answers this, or the role has to come from
  somewhere else — the address the device actually configured from, or the
  image saying what it is, which two different builds already do.
  criterion now: ISC-7's structural claim stands as written and closed. The
  role's *source* is recorded as unsettled, and settling it is part of ISC-6,
  where a board booted from the application page makes the comparison possible.
- conjectured: the handover failing to reach the application image meant the
  reconfiguration trigger did not work, or the image in the slot was not there.
  refuted by: the controller's own registers. The image is in the slot, read
  back byte for byte against the sender's checksum; the trigger fires every
  time, and the device reconfigures. What the registers showed was an effective
  boot address four times what was written — the register counts words — and,
  once that was corrected, an attempt on the right address that still ends in
  a fallback.
  learned: two separate faults were hiding behind one symptom, and the second
  was invisible until the first was fixed. The address units were settled by
  the device reporting the address it came through, which is a measurement the
  design had never asked for.
  criterion now: ISC-6 additionally requires the application image to be in
  whatever form the configuration logic will boot from a non-zero page, which
  is not a raw compressed bitstream and is not yet established.
- conjectured: the boot address register counts 32-bit words, because every
  value written came back at four times its size from the controller's
  previous-state sources.
  refuted by: the documented behaviour, which says the opposite of what the
  readback suggests. The register holds bits [23:2] of a 24-bit byte address —
  the address goes in as itself with the low two bits clear — and the
  previous-boot-address sources report it shifted up by two. A correct write of
  0x100000 therefore reads back as 0x400000 and looks four times too large.
  learned: the measurement was real and the inference from it was backwards.
  Writing 0x040000 to "correct" it aimed the device at 0x040000, and the run
  that finally had the right image in the slot was aimed at the wrong address
  by this very fix — so the two halves of the answer were never true at the
  same time. A readback is not necessarily in the same units as the write, and
  nothing about the register said which way the difference ran.
  criterion now: ISC-6 is evidenced with the boot address written as a byte
  address, and any future claim about a register's units names whether it was
  established from a write, a read, or both.
- conjectured: byte-for-byte ASMI readback proved that the extracted `.rpd`
  range was present in the application slot in the form configuration would
  consume.
  refuted by: full-flash Quartus Examine captures before and after a vendor JTAG
  write. The loader-written slot was the bit reversal of the `.rpd` range; the
  vendor-written slot matched the range exactly.
  learned: readback through the same representation boundary can prove storage
  consistency while missing a format conversion. An independent path has to
  compare the representation consumed by the next subsystem.
  criterion now: a field-installed configuration image is checked against a
  Quartus-written flash capture, then demonstrated by configuring from it.
- conjectured: the cable or host network path was preventing packet traffic,
  because PHY link was up but LiteEth received no frames and the host could not
  resolve ARP.
  refuted by: the same path was known-good from the Arty project, and an
  internal diagnostic found that the PHY had sampled operation-mode register
  `0x0021`: NAND-tree test mode was active. MDIO and copper link remain valid in
  that mode, but normal MII traffic does not.
  learned: the board's 1 kOhm pull-up on INTRP left the sampled NAND-tree bit
  set despite the intended reset-time strap. Clearing OMSO bit 5 and selecting
  MII changed the register to `0x0001`; receive frames appeared immediately and
  UDP echoed end to end.
  criterion now: PHY bring-up verifies and normalizes the operation-mode
  override; link alone is not evidence that the MII datapath is operational.

- conjectured: the PHY did not answer MDIO address zero, so reset, straps,
  address or wiring was wrong.
  refuted by: a line-level diagnostic. AXI read LiteEth's scratch register as
  `0x12345678`, driving MDIO low and high read back `0/1`, turnaround was valid,
  and the raw identifiers were `0x0045:0x2ac1`, exactly the expected values
  shifted left by one with an idle bit appended.
  learned: the PHY was answering every frame. Sampling after the MDC rising
  edge consumed the first data bit during turnaround. Sampling while MDC is low
  before clocking the next bit returns `0x0022:0x1560`.
  criterion now: ISC-10 identifies the expected PHY and reports both physical
  cable states. A valid turnaround alone does not establish correct bit phase.

- conjectured: read source 3 was valid for the current-mode register because it
  is the source that returns values written to the controller's parameters.
  refuted by: the first application boot. Register 0 read `1 1 1 0` at sources
  0 through 3, while the JTAG recovery image read `0 0 0 0`.
  learned: source 3 is a parameter write-back path, not a universal read source.
  Read-only state uses source 0 for the current value.
  criterion now: role detection reads register 0 source 0 and is evidenced by
  the application image remaining up after handover.

## Verification

| ISC | Evidence |
|-----|----------|
| ISC-37 | 2026-12-11: after the corrections, a reader that did not write them checked about 135 statements of the changed text against the code: 123 consistent, 12 wrong, 8 not settled from the tree. Each of the 12 was confirmed in the code and corrected. The corrections to those 12 were checked by their author only. |
| ISC-38 | 2026-12-11: `README.org` holds the sections "How it works, in simple terms", "An update, step by step", "Every start", "How the configuration flash is partitioned" and "What is standard and what is custom" with its three comparisons; five figures (system, update steps, start decision, flash partitions, record layout). |
| ISC-39 | 2026-12-11: the change set lists `.org` files, `isa/ISA.md` and `mk` only. |
| ISC-40 | 2026-12-11: scratch copies at `429bccb` and `7f399b0`, after `make scan` in both: 85/85 `make -n` outputs identical over updater, bringup, bringup-rtl, probe-rsu, probe-tse x 17 targets; with the software sources and placeholder images present, `all`, `sta`, `niosv-apps`, `cfgmem`, `flash` identical; a planted recipe change was detected. `make test` under GHDL 6.0.0 passed under both, and failed with a pass pattern that never appears. `make test` under `quartus` still refuses. |
| ISC-29 | `make cfgmem` generated Page_0 at `0x000000` and Page_1 at `0x100000`, converted the page-aware POF to Intel HEX, and wrapped it as `images/recovery.jic`; `quartus_pgm` programmed it with CRC verification, and an `EI` Examine capture matched all bytes below the separate boot-state sector. |
| ISC-30 | Physical cold boot with the record aimed at golden reached `role=RECOVERY`; `/tmp/tei0009-cold-recovery-raw-jic-20260821-100444.log`. |
| ISC-31 | Cold boot first reached application; explicit `SWITCH` repeated it and `wdt_kick` advanced 96→118. |
| ISC-32 | `GOLDEN` returned application to reachable recovery twice, each without JTAG intervention. |
| ISC-33 | F5 erase rerun: 46 begin/45 complete markers, autonomous recovery in `/tmp/tei0009-f5-erase-autonomous-recovery-20260821-103542.log`, then normal update `0x0002000F` and application boot. |
| ISC-34 | F5 program rerun: 70 begin/69 complete markers, autonomous recovery in `/tmp/tei0009-f5-program-autonomous-recovery-20260821-105705.log`, then normal update `0x00020010` and `wdt_kick` 96→118. |
| ISC-35 | F10 rerun halted after the `0x1F0000` erase marker; cold boot answered recovery/golden with factory-fresh version zero, and `EI` capture `/tmp/tei0009-f10-examine.log` showed one valid format-3 golden record. |
| ISC-36 | An attended field build reported `write to the protected region: refused`; independent before/after `EI` captures gave the same golden-region SHA-256 `4d3d0866…82382e7`. |
| ISC-1 | Closed from the real two-image conversion map generated on 2026-08-20. `updater/images/recovery.map` places Page_0 at `0x00000020..0x000B8D79` (757,082 bytes), Page_1 at `0x00100000..0x001B8D98` (757,145 bytes), and the flash-map ICD reserves the final 64 KiB sector at `0x001F0000..0x001FFFFF` for boot state. The application image ends 225,895 bytes before that sector; all three regions fit inside the 2,097,152-byte EPCQ16. These are the finished integrated images, not the bring-up design. |
| ISC-2 | Closed by reading `doc/icd_flash_map.org`. It identifies both fitted devices and every region: EPCQ16 factory page (field-unwritable), application page (updater through ASMI), and 64 KiB boot-state sector (arbiter/updater); IS25LP128F staging buffer (updater). It records the measured EPCQ16 64 KiB erase unit and the staging device's 4 KiB sector / 64 KiB block erase geometry, plus each writer and the side effects of access. |
| ISC-26 | On hardware, through the full chain — processor, Avalon, wrapper, ASMI engine, ASMI block, device pins — the device answers `0x15`, stable across repeated reads. Non-degenerate, so the path returns device data rather than a stuck bus. *That value is the JEDEC device ID, read by `read_rdid` / opcode 0x9F, which is the only identification command the system enables — it is not the Altera silicon ID, and the console's `silicon id:` label is wrong. `quartus_pgm` reports the silicon ID of the same device as `0x14` while successfully erasing, programming and CRC-verifying it as an EPCQ16. Two registers, two values, no contradiction.* |
| ISC-23 | On the same hardware run: a write issued at `0x000000`, inside the golden image, reported `write to the protected region: refused`, repeatedly. The refusal is raised by the wrapper's window check before any strobe reaches the IP. |
| ISC-18 | Demonstrated end to end on 2026-08-18, in this order. (1) `make flash` wrote `updater.jic` to the EPCQ16 through the serial flash loader, CRC-verified, 0 errors. (2) `-o "IRB;updater.jic"` erased the device and blank-checked it clean. (3) Power cycle: the FPGA came up unconfigured — `juart-terminal` reported no JTAG UART, against a baseline taken before the erase — while `jtagconfig` still enumerated `Arrow-USB-Blaster [ARA40529-TEI0009]` / `020F50DD 10CL055`. Dead board, live JTAG. (4) `make flash` restored it, CRC-verified. (5) Power cycle: the board booted the restored image and the Nios V printed `configuration flash probe` / `silicon id: 0x15` / `write to the protected region: refused`, looping. The blank-check in (2) is a pass-on-emptiness, so it was controlled: re-run against the programmed device it returns `Error (209026): Blank-Check failed on device 1`, exit 3. No jumper was moved at any point — JTAG configuration reaches the device with MSEL still strapped to AS. |
| ISC-28 | On hardware, 2026-08-18, looping: `after erase 100000: ff ff ff …` then `after write 100000: de ad be ef 01 23 45 67 ff …` and `write path: read back what was written`. A separate one-byte write at `0x100100` read back `a5 ff ff ff`, so the page write is not padding or repeating. Erase unit located by markers at +0x0000…+0x18000: everything through +0xC000 erased, +0x10000 and +0x18000 survived — 64 KiB. The markers were read back and shown present before the erase, so the erased result is a change and not an absence. |
| ISC-27 | 19 checks pass under GHDL against a flash model that enforces the engine's own enable conditions. The bench was run red first: against the wrapper as it stood, 6 checks failed, including every one that requires a write or erase to take effect. |
| ISC-5 | On hardware, 2026-08-18: `boot address wrote 123400, by source: 000000 00000c 00000c 123400` — the value the processor wrote, returned by the controller at read source 3. Confirmed as an interface property rather than a coincidence by a second register in the same run: `watchdog wrote 0abcde, by source: 000000 000003 000000 000cde`, whole but for the field being twelve bits wide. Reconfiguration was not triggered: the page holds no image. |
| ISC-4 | On hardware, 2026-08-18. Each degradation produced deliberately and put through the same path a start takes: `boot state damaged: record is damaged` → `degraded to factory fresh: valid, slot golden, attempts 00`; `boot state from a newer writer: record was written by a newer format` → same degradation. A round trip carries fields: `boot state round trip: valid, slot application, attempts 02`. The absent case appeared on its own the first time the sector was read blank: `no record has ever been written`. Degradation at an actual start, not mid-run: the program leaves the record damaged, and the next start opens with `boot state as found: record is damaged` followed by the rewrite — observed across two consecutive starts. |
| ISC-3 | The range check is a generic on the wrapper, not a register, so no software argument can move it, and there is no force parameter anywhere in the accessors. Every write to the configuration device goes through one module: a grep over the rest of the program for `ASMI_BRIDGE_BASE` and `IOWR_32DIRECT` returns only the remote update controller, a different peripheral — the same grep matches a planted line, so its silence means something. The refusal is demonstrated rather than argued, on every pass: `write to the protected region: refused`. Because the chokepoint is in fabric, this holds for field code not yet written as well as for the code that exists. |
| ISC-7 | One site. `MODE_APPLICATION_BIT` appears once, inside `arbiter_is_application_image()`, and every other place calls that function — `grep -rn 'MODE_APPLICATION_BIT\|arbiter_is_application_image' sw/` returns the definition, the declaration, and call sites only. A sweep for the negative form (`!= BOOT_SLOT_GOLDEN`, `== BOOT_SLOT_GOLDEN`, `not_golden`) returns three hits, all inspected: they are about what the *record asks for* or are the probe's own preconditions, not about which image is running. The same pattern matches a planted line, so the absence of a fourth means something. |
| ISC-6 | Closed on hardware 2026-08-19 through the field path. The loader received the 641,456-byte application page, reported `the transfer matches its checksum`, read the entire slot back, reported `flash holds the image that was sent`, and committed the application record. Recovery then reported `slot application, attempts 00` and triggered `0x100000`. The JTAG UART disconnected and reconnected to `configuration flash probe, running the field-updatable image`; register 0 source 0 changed from `000000` to `000001`; the image reported `arbiter: running the application image` and remained running. The same handover was first controlled against a vendor JTAG write of the application page, which isolated and exposed the field loader's per-byte bit-order defect before this final run. |
| ISC-8 | Reclosed on hardware 2026-08-20 after F6 proved the previous closure was probe-only. A real application page was built with `APPLICATION_HANG_BEFORE_ACCEPT=1`, paired with a normal `ARBITER_PROBE=0` recovery page, converted into a two-page JIC and written with CRC verification. Recovery armed the remote-update user watchdog before each application handover; the application configured but stopped before boot acceptance, so the watchdog returned to the factory page. The production arbiter autonomously counted the failed handovers and settled at `OK STATUS role=RECOVERY slot=GOLDEN reason=ATTEMPTS attempts=0 installed=0x00020007`. A diagnostic ELF then read the same durable record as `golden after exhausted attempts` and printed `golden is running because the application image did not come back`. No probe build participated in the retry sequence. The healthy control found two more defects before close: acceptance was initially after network startup, and a one-shot timer reset did not keep a running application alive. Acceptance now precedes all network work and the application services the watchdog cooperatively; the exact field-installed page then remained application for two minutes under repeated `STATUS`, with `wdt_kick` advancing 81 to 916, attempts fixed at zero, and no recovery transition. |
| ISC-9 | Platform Designer generated a system where the Nios V data manager reaches the LiteEth AXI-Lite slave at `0x100000..0x13FFFF`; the BSP records a 262,144-byte span and platform IRQ 1. A full `make sta` on Quartus Prime Lite 22.1std fitted the integrated system at 9,134 logic elements, 4,755 registers and 607,312 memory bits. Timing passed at every reported corner: worst setup slack 8.411 ns, worst hold slack 0.053 ns, and zero unconstrained input or output paths. `updater.sof` exists and the assembler report has no `115003` or `12192` Nios V licensing warnings. No hardware network claim is made here; that starts at ISC-10. |
| ISC-10 | Closed on hardware 2026-08-19 through LiteEth's Clause 22 MDIO registers. Software identified the fitted KSZ8081 as `0x0022:0x1560`, cleared power-down, isolation and loopback, enabled auto-negotiation and requested a restart. With the Ethernet cable connected, status changed from `0x7849`/link down during negotiation to `0x786d`/link up. After the cable was physically removed, three consecutive reports read `0x7849`/link down. |
| ISC-11 | Closed on hardware 2026-08-19 from a cold FPGA configuration. Before sending UDP, the host neighbor table already learned `192.168.1.50` as `02:00:00:00:00:50` from ARP, without a host-initiated ping. A Python UDP client sent `ISC-11 cold-ARP UDP echo` to port 5001 and received the identical 24 bytes from the board in 59 ms. The JTAG UART logged `ethernet: UDP echo 1, 24 bytes`; periodic reports showed the polling MAC receiving frames and `etharp_tmr()` calls advancing from 0 to 15. This required clearing the KSZ8081's sampled NAND-tree mode (`OMSO 0x0021` to `0x0001`) and regenerating LiteEth's packet SRAM little-endian for the Nios V. The final 128 KiB design passes all 19 GHDL tests, fits, meets timing with 8.567 ns setup and 0.104 ns hold slack, and has zero unconstrained paths. |
| ISC-12 | Closed on hardware 2026-08-19 against tftp-hpa at `192.168.1.215`. The client first retrieved `probe.txt` as 768 bytes / CRC-32 `ab856c05`, exercising a short final DATA block, then `probe_1024.txt` as 1024 bytes / `68324ef9`, exercising the zero-byte terminal block required for an exact multiple of 512. It then streamed the published `update.sha` manifest as 117 bytes / `542f9db1` and `update.bin` as 4,297,288 bytes / `df0b6a46`; all four lengths and CRCs matched the host files. JTAG UART ended with `TFTP: all retrieval checks passed`. The sink counted and checksummed each in-order block without retaining the whole file or writing either flash device. At completion the MAC reported 8,689 received frames and zero lwIP drops. |
| ISC-13 | Closed on hardware 2026-08-19. The board fetched the published manifest and reported `format 1, length 4297288, version 0x00020001, sha256 4c...92`. The same published candidate was evaluated as older than installed `0x00020002` and refused; with force it was accepted; against installed `0x00020001` it was classified as identical and skipped by the version-policy stage. No flash write occurred. An equal version remains only a skip candidate until ISC-15 proves the installed slot digest, preserving the F11 recovery requirement. Host parser tests pass 24/24 across valid layouts, malformed values, missing/duplicate/unknown keys, future formats and every version-policy branch. Boot-state migration tests pass 6/6, and hardware independently observed a valid format-2 record reported as previous and rewritten as format 3 with `installed_version=0`. The 192 KiB integrated design passes all 19 GHDL checks, fits, meets timing at every corner and has zero unconstrained paths. |
| ISC-14 | Closed on hardware 2026-08-19 with destructive arbiter checks disabled. The target first passed the FIPS `abc` known-answer vector, then streamed 4,297,288 bytes of `update.bin` through SHA-256 and matched manifest digest `4c86e2b42a0fc8f130a2fe9523aa5aeabcfeebd1ccd81d9808217932f4205292`. For the mismatch injection, the expected digest of the deterministic 768-byte fixture was changed by one bit; the verifier returned digest mismatch. For the short injection, that same 768-byte file was declared as 769 bytes; the verifier returned length mismatch. Before verification, firmware captured a 16-byte EPCQ sentinel at `0x100000` and the monotonic ASMI erase/program attempt counters. All were unchanged after the successful full-image check and after each injected abort. The verifier module has no flash include or accessor and exposes no force argument. Host SHA-256 tests pass 4/4, including the 56-byte padding boundary and chunk independence. |
| ISC-15 | Closed on hardware 2026-08-19, in two runs against the published 641,456-byte `update.bin` / manifest version `0x00020002` / digest `ab48edc4...310f3ac5` served by tftp-hpa on UDP 69. A staging-only build stopped exactly where it was told to: `verify-network` before any flash write, `stage` after identifying the IS25LP128F as `9d:60:18`, `verify-stage` on a read-back digest, then `staged and verified` with the ASMI erase and program counters unmoved — the ordering tripwire compares those counters and would have aborted the run had either advanced. The full build then executed the whole pipeline in the order the ICD requires, each step announcing itself: `verify-network`, `stage`, `verify-stage`, `invalidate` (durable record aimed at golden), `install` (EPCQ application erase and program), `verify-EPCQ` (logical bytes re-reversed and hashed), `commit`. Result: `installed and committed`. The record written by the commit was read back on the next start as `valid, slot application, attempts 00, installed 00020002`. Re-running against the identical published version did not skip on the version claim: it printed `hashing installed EPCQ slot`, matched the digest, and only then reported `digest and record match; skipped` — which is the F11 requirement ISC-13 deferred to here. Host tests pass 6/6 boot-state, 24/24 manifest, 4/4 SHA-256; the 18 GHDL assertions on the ASMI wrapper end in `ALL TESTS PASSED`; a clean Quartus build fits, produces the `.sof`, and reports zero unconstrained paths. Timing is *not* clean: see the open hold item in Decisions. |
| ISC-16 | Closed on hardware 2026-08-20, both roles. Four verbs on UDP 6100, contract in `doc/icd_control_channel.org`. **Recovery role:** `STATUS` answers with role, slot, reason, attempts, installed version, live mode register and record state, identically for `STATUS`, `status` and `Status\r\n`. `UPDATE` answers twice as the contract requires — `OK UPDATE started` at once, then the result — and was exercised on both paths: the digest-gated skip, and a genuine install of a newly published 757,145-byte image at version `0x00020003`, which committed and read back as `installed=0x00020003`. `GOLDEN` and `SWITCH` each replied before reconfiguring, and the JTAG connection dropped mid-session both times, which is the device reconfiguring out from under the processor. The pair is reversible and was observed to be: `slot=GOLDEN reason=OPERATOR` after one, `slot=APPLICATION reason=NONE` after the other, with `installed` untouched by either. **Application role,** entered by installing this firmware into the application page and switching into it — the board self-configured from the EPCQ and answered `role=APPLICATION ... mode=000001` against `mode=000000` in recovery, so the role is read from the hardware and not from a build flag: `UPDATE` gives `ERR UPDATE not available in the application role`, `SWITCH` gives `ERR SWITCH already running the application image`, `STATUS` and `GOLDEN` both work, and `GOLDEN` returned the board to recovery. **Bad weather** in both roles: empty gives `ERR - empty request`, unknown gives `ERR - unknown verb` without echoing the input, `STATUS now` / `UPDATE FORCE` / `GOLDEN now` all give `ERR <VERB> no arguments accepted`, and the length rule was checked as a pair — 65 bytes answered with silence, 64 bytes answered normally, so the silence is the rule and not a dead socket. **Concurrency** against a real multi-minute install, not the fast path: `ERR UPDATE already running`, `ERR SWITCH an install is running`, `STATUS` normal throughout. The whole surface works with the console compiled out and detached. |
| ISC-17 | Closed on hardware 2026-08-20, driven by `host/hostile.sh` so the injections are named and repeatable. Seventeen malformed inputs — NUL inside a verb, bytes 0x80-0x8F, control characters 0x01-0x0F, a partial verb, a verb with a binary suffix, two verbs in one datagram, format-string bait `%s%s%s%n`, whitespace-only, 64 separator bytes — each answered per the ICD with no state change; leading whitespace and trailing separators are accepted as the wire format says, everything else is `ERR - unknown verb` or `ERR - empty request` without echoing the input. Seven oversized payloads at 65, 100, 512, 1400, 2000, 8000 and 65,507 bytes were all dropped in silence, and the 64/65-byte pair pins that silence to the length rule rather than to a dead socket. A flood of 5,000 mixed `STATUS`/`UPDATE`/binary datagrams in 0.2 s left the board answering normally. Across the whole campaign `cfg_erase`, `cfg_write`, `stg_erase`, `stg_write` and `refused` were unchanged at zero. **That zero is meaningful because the same counters were then driven by a real install:** republishing the manifest at `0x00020004` and sending one `UPDATE` moved them to `cfg_erase=14 cfg_write=2960 stg_erase=20 stg_write=2958`, and every one of those reconciles exactly with the pipeline's own arithmetic — 757,145 bytes is 2,958 pages of 256, twelve 64 KiB configuration erases plus two boot-state sector writes, eleven 64 KiB staging blocks plus nine 4 KiB sectors. The instrument is not merely non-zero, it is correct. |
| ISC-20 | Closed on hardware 2026-08-21. Recovery installed and read-back verified a distinct 758,662-byte application page for manifest `0x0002000A`, then a fault build held before commit while the durable record remained `slot=GOLDEN installed=0x00020009`; physical power was removed. Cold production recovery reported that same stale record with all effect counters zero. One plain `UPDATE` returned `installed and committed` and produced `slot=APPLICATION installed=0x0002000a` with exactly `cfg_erase=1 cfg_write=1 stg_erase=0 stg_write=0`, proving it changed only the record. `SWITCH` then reached the application with attempts zero and watchdog servicing active. The first attempt exposed and directly refuted an equal-version-only reconciliation rule: a newer interrupted commit left an older recorded version and unnecessarily performed a full reinstall. Production now also reconciles a complete slot whenever the durable record points to golden. Raw observations are in the F11 row of `doc/fault_campaign.org`. |
| ISC-19 | Closed on hardware 2026-08-21: every F1–F11 injection is recorded in `doc/fault_campaign.org`, and all eleven rows now pass. The final F5 erase/program and F10 reruns used the exact raw-data manufacturing JIC and recovered autonomously after physical power restoration. |
| ISC-25 | Closed by inspection of the completed campaign table and evidence sections on 2026-08-21. Every row names its fixture or fault build, injected condition, direct wire/console/counter/hardware observation, restoration and raw log; rejected non-discriminating attempts remain documented rather than promoted to evidence. |
| ISC-21 | Closed 2026-08-20. `doc/icd_boot_arbiter.org` written for this target — the Arty design had one and this repository had none, which was the actual gap. It documents what replaces the PS: image selection is the `altera_remote_update` controller and nothing else, so the arbiter is software running *after* configuration rather than a hook inside it. Carries the role decision and its single site, the record fields the arbiter uses, the decision order including why a start that changes nothing must not spend a sector erase, the four-operation reconfiguration sequence, and the boot-address encoding with the readback that reports it shifted up by two. `doc/icd_flash_map.org` was already rewritten for this target and gained the staging-flash interface and the observed pipeline ordering; its remaining Arty references are deliberate contrast — *why this is not the Arty map* — not staleness. `doc/icd_control_channel.org` is new for this target. `doc/icd_manifest.org` carries its own confirmed-unchanged line for format 1, which is what the criterion asks of it. All 19 `file:` cross-links across the documentation resolve, verified with a planted broken link to prove the check discriminates. |
| ISC-22 | Closed 2026-08-20 by a scan split in two, because the undifferentiated grep is not the claim. *This project's identifiers in `mk/` — zero:* `tei0009`, `flashprobe`, `Trenz`, `Arrow`, `ARA40529`, `liteeth`, `KSZ8081`, `IS25`, `probe_rsu`, `updater_sys`, `maccore` all absent. *Device-family names in the framework logic* — `mk/make/`, `mk/Makefile`, `mk/scripts/` — five occurrences, each inspected: a Vivado part number in a parameter-format comment, a Quartus error message telling the user to name their own configuration device, and three comments in `vivado.mk` about FSBL naming. The sharpest of those is `zynq_fsbl`, which this framework hardcoded once before and had to be fixed; it now appears *only* in comments — a grep for it outside comment lines returns nothing — and those comments exist to say "DISCOVERED, not named: naming any of them here would bake a device family into a framework meant to outlive one". The remaining 41 hits are in `mk/example/` (an example project is concrete by definition), `mk/README.md` and `mk/TODO.md` (provenance), and commented examples in the `mk/project.mk` template, which is exactly what the template rule prescribes. A planted `EPCQ16 tei0009` line in `mk/make/common.mk` was caught by the scan and reverted, so the clean result is not a broken grep. |
| ISC-24 | Closed on hardware 2026-08-20, in two halves, each with the absence measured rather than assumed. *No server:* `tftpd` stopped and confirmed gone two independent ways — nothing listening on port 69, and a `curl` fetch failing — then the board reconfigured into the factory page, booted from flash and answered `STATUS` normally. An `UPDATE` against the absent server did not hang the board; `STATUS` kept answering during and after. *No cable:* the Ethernet lead was physically removed and the board carried straight on — PHY `status` moved `786d` to `7849`, and the heartbeat advanced 48 to 64 across the transition. With the cable still out, a complete cold bring-up was performed over JTAG: FPGA reconfigured from scratch, processor reset, and the whole start ran with no network in existence — PHY identified, auto-negotiation restarted, lwIP bound `192.168.1.50/24` and the UDP echo port with no link, boot state read as `valid, slot golden, attempts 00, installed 00020004`, arbiter decided, loop cycling across three passes at sixteen heartbeat toggles each. Nothing blocked on the network at any point. The control that makes this a measurement: while the cable was out the host could not reach the board at all, so the condition was real. On replug the board recovered by itself with no reboot — link up, the control channel bound, `STATUS` answering. All observations were taken against firmware loaded over JTAG rather than the image in flash, which is two generations older. |

| ISC-42 | Closed 2026-12-11. The origin lists one push mirror to the GitHub repository, on every push and every 8 h, last sync without error; `git ls-remote` gives the same commit for `main` on both sides, and GitHub has no other branch. A fresh clone of the origin holds one commit with the public identity as author and committer. |
| ISC-41 | Closed 2026-12-11 on the recreated GitHub repository, read without logging in. Its only branch is `main`, equal to the origin; every commit there has the public identity as author and committer; the tracked files and the README give zero hits for name, personal address, home path and licence number, and the same scan detects a planted hit. Three commits of the replaced history are refused by hash (the live head is served, so the probe works), and the public activity list holds one entry, the creation of `main`. |
