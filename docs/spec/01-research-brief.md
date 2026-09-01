# quendor Research Brief: Z-Machine Prior Art

**Project:** quendor (private GitHub `jeremytieman/quendor`)  
**Scope:** Prior-art research only — not a full VM or story-file implementation spec  
**Audience:** Team planning a clean-room shared core for Linux TUI + Android  
**Date:** 2026-08-31 (PT)  
**Policy:** Do not download or store Infocom commercial story-file binaries. Public non-Infocom z-code / Blorb samples and public test suites may be cited by URL.

---

## 1. Executive summary (what is authoritative)

### Bottom line

For a modern clean-room Z-machine, the **authoritative behavioral definition** is:

> **The Z-Machine Standards Document, Version 1.1**  
> (9th revision May 2006; errors corrected February 2014)  
> https://inform-fiction.org/zmachine/standards/z1point1/

It covers **story-file Versions 1–8**. It is the community consensus replacement for “whatever Infocom’s interpreters happened to do.” Infocom’s own shipped interpreters **do not fully conform** to this document (bugs and historical drift); the Standard deliberately chooses among conflicting Infocom behaviors and adds post-Infocom features (marked `***[n.m]`).

Companion formats that are **not part of the Z-machine opcode semantics**, but are de facto required for a modern player:

| Format | Role | Authoritative location |
|--------|------|------------------------|
| **Quetzal 1.4** | Cross-interpreter save files (`FORM`/`IFZS`) | https://ifarchive.org/if-archive/infocom/interpreters/specification/savefile_14.txt |
| **Blorb 2.0.5** | Resource packaging / multimedia envelope (`FORM`/`IFRS`) | https://eblong.com/zarf/blorb/ and https://github.com/iftechfoundation/ifarchive-if-specs |
| **Treaty of Babel** | Bibliographic metadata (often embedded as Blorb `IFmd`) | https://babel.ifarchive.org/ |

### Version reality in one paragraph

**Infocom shipped Versions 1–6** (internally ZIP / EZIP / XZIP / YZIP). **Versions 7 and 8 are post-Infocom Inform extensions** (Graham Nelson, ~1995, driven by large games such as *Jigsaw*). They are **real, specified, and widely implemented** — not folklore — but they were **never Infocom products**. V7 is nearly unused in the wild; V8 is the common large-file Inform target. Claims of Infocom “V7/V8 games,” or of phantom versions beyond 8 as shipped Infocom formats, are folklore.

### What to treat as secondary / superseded

- Standards **0.2** and Marnix Klooster’s rewrite *The Z-machine, And How To Emulate It* (`zmach06e`) — historical, superseded.
- Blog posts, Wikipedia/HandWiki summaries, and IFWiki tables — useful indexes, **not** normative.
- Infocom internal ZIP/EZIP/XZIP/YZIP docs — valuable **historical** primary sources for Infocom intent, but not the modern Standard.

### Clean-room implication for quendor

Study open-source interpreters (Frotz, Bocfel, ZVM, Zoom, etc.) and public specs freely. Prefer the Standards Document over reverse-engineering any single interpreter. Use public Inform / ZILF / test-suite story files for validation. **Do not** ingest commercial Infocom `.z3`–`.z6` / `.dat` binaries into the repo or CI caches.

---

## 2. Version reality check (1–8): what exists, evidence

Story-file Version is byte `$00` of the file. Filename suffixes `.z1`…`.z8` are conventions; Infocom often used `.dat` / `.zip` (ZIP = Zork Interpreter Program — **not** PKZip).

### Summary table

| Ver | Origin | Shipped games? | Approx max size | Packed addr scale | Notes |
|-----|--------|----------------|-----------------|-------------------|-------|
| **1** | Infocom (1979) | Extremely rare fossils | ~128K class | early encoding | Shift-lock text encoding; no checksum/`verify` as later |
| **2** | Infocom | Extremely rare fossils | ~128K class | early | Abbreviations (32); serial appears |
| **3** | Infocom (“Standard” / ZIP) | **Majority** of Infocom catalogue | 128K | ×2 | Status line opcode; `verify`; most classic games |
| **4** | Infocom (“Plus” / EZIP) | Few titles | 256K | ×4 | Larger games; timed input precursors |
| **5** | Infocom (“Advanced” / XZIP) | Several + Solid Gold reissues | 256K | ×4 | Colour, fonts, sound, undo, 9-letter dict |
| **6** | Infocom (YZIP) | Four graphical titles | 512K (w/ offsets) | ×4 + routine/string offsets | Mouse, pictures; **platform-dependent** story files |
| **7** | Inform extension (Nelson) | Almost never used | 512K (w/ offsets) | ×4 + offsets (like V6) | Same opcodes as V5; rare in practice |
| **8** | Inform extension (Nelson) | Common for large Inform games | 512K | ×8 | Same opcodes as V5; preferred large Z-code target |

Evidence anchors:

- Standards Document **Appendix D** (history): Infocom made six main Versions (1–6); “Two new formats, versions 7 and 8, have recently been devised to cope with large Inform games.”  
  https://inform-fiction.org/zmachine/standards/z1point1/appd.html  
  (also mirrored as “current”: https://www.inform-fiction.org/zmachine/standards/current/appd.html)
- Standards Document **Appendix F** (canonical Infocom story list by Version):  
  https://www.inform-fiction.org/zmachine/standards/z1point1/appf.html
- Preface: “Eight Versions of the Z-machine exist…”  
  https://inform-fiction.org/zmachine/standards/z1point1/preface.html

### Version-by-version evidence

#### Version 1 — real, nearly extinct

- **Standards App F lists one Infocom file:** *Zork I* `5.` (no serial code).
- Architecture (header, memory thirds, stack, object tree, dictionary, instruction format) already present (App D).
- Text used **shift-lock** characters (removed in V3).
- App C: “Version 1 and 2 games are extinct, though there are a few fossils in the hands of collectors.”  
  https://www.inform-fiction.org/zmachine/standards/z1point1/appc.html
- **Conflict / folklore:** Matthew Russotto’s Infocom Version List also lists *Zork I* release `2` / serial `AS000C` as Version 1 (http://www.russotto.net/zplet/ivl.html). HandWiki-style summaries sometimes say “only two version 1 files.” **App F of the Standards Document is the conservative canonical list; Russotto may reflect additional collector specimens.** Treat count of V1 files as “≥1, possibly 2+ fossils,” not a folklore “V1 never existed.”

#### Version 2 — real, nearly extinct

- **App F lists two:** *Zork I* `15.UG3AU5`, *Zork II* `7.UG3AU5`.
- Minor enhancement over V1: abbreviations bank (32), serial number field (not always YYMMDD — `UG3AU5` is famous).

#### Version 3 — real, dominant Infocom era

- Vast majority of Infocom titles (Deadline, Enchanter, Hitchhiker, Planetfall, classic Zork I–III releases, etc.) — see App F tables.
- Text encoding alphabet change; abbreviations expanded to 96; `verify` + checksums; status-line reprint opcode.
- Special cases still V3:
  - *Seastalker* — upper-window sonar (primitive split-screen).
  - *The Lurking Horror* — sound effects (Amiga path historically).
- Public-domain / freely redistributable Infocom-era curios cited by the Standard itself: Four-In-One Samplers (`55.850823`, `97.870601`), Mini-Zork. (**Still: do not put commercial Infocom binaries in quendor.** Samplers are historically called out as public; verify current licensing before bundling.)

#### Version 4 — real, small Infocom set

- App F: *A Mind Forever Voyaging*, *Bureaucracy*, *Nord and Bert*, *Trinity*.

#### Version 5 — real

- App F: *Beyond Zork*, *Border Zone*, *Sherlock*, Solid Gold revisions of several V3 games, German *Zork I* beta (alphabet table), etc.
- Features driving V5: character graphics, timed input, sound, undo, richer dictionary.

#### Version 6 — real, graphical, platform-split

- App F: *Arthur*, *Journey*, *Shogun*, *Zork Zero* — **separate story files per Mac / Amiga / Apple II / IBM**.
- Rule of machine-independent story files was **dropped**; Standard §§8.8 and 16 are full of platform footnotes.
- Highest clean-room cost for “complete” support; many modern terps give **partial** V6.

#### Versions 7 and 8 — real, post-Infocom, not Infocom folklore

- Invented by Graham Nelson so Inform could exceed V5’s practical 256K ceiling.
- Behaviorally **equivalent to Version 5** except: version byte, packed-address meaning, maximum size, header word at `$1A`, and `verify` nuances (as stated in older 0.2-era material and retained in spirit in 1.x).
- **V7:** packed scale ×4 **plus** routine/string offsets (like V6 addressing extension). Awkward for Inform’s “is this packed value a string or a routine?” property model unless offsets match; hence **almost never used**.
- **V8:** packed scale **×8**, up to 512K, no split offsets needed for Inform’s model — **preferred**.
- Historical discussion: https://intfiction.org/t/a-historical-question-why-was-z-machine-version-8-invented/76832  
  Inform 5.5 release notes already preferred V8 and shipped Zip patches.

#### Folklore to reject

| Claim | Verdict |
|-------|---------|
| “Infocom made versions 1–8” | **False.** Infocom 1–6; Inform 7–8. |
| “Version 7 doesn’t exist / isn’t in the Standard” | **False.** Specified; just rare in story files. |
| “Version 9/10 Infocom formats” | **Not part of Standards Document 1.1.** Ignore for quendor unless a later formal extension appears. |
| “V1/V2 never shipped” | **False.** Rare fossils; App F enumerates them. |
| “`.zip` story files are PKZip” | **False historically** (Infocom ZIP); today the collision is real — prefer `.z3`–`.z8` / Blorb. |

### Internal Infocom names (useful when reading ZIP specs)

| Marketing / Standard | Infocom interpreter line |
|----------------------|--------------------------|
| V1–3 | ZIP |
| V4 | EZIP / LZIP |
| V5 | XZIP |
| V6 | YZIP |

Primary historical dump: `infocom-zip-specs.zip` on the IF Archive  
https://ifarchive.org/if-archive/infocom/interpreters/specification/infocom-zip-specs.zip  
(Infocom internal ZIP/EZIP/XZIP/YZIP documentation, transcribed; **historical**, not the modern Standard.)

---

## 3. Primary sources ranked (with URLs, quality notes)

### Tier A — normative for clean-room behavior

1. **Z-Machine Standards Document 1.1** (web)  
   https://inform-fiction.org/zmachine/standards/z1point1/  
   Index hub: https://inform-fiction.org/zmachine/standards/  
   **Quality:** Authoritative. Merges Bracey/Penney 1.1 changes into Nelson 1.0 text (David Fillmore, Feb 2014). Mark extensions with `***[n.m]`.  
   **Caveat:** Known residual ambiguities; IFTF maintains a working tree of proposed clarifications (not yet a published 1.2):  
   https://github.com/iftechfoundation/Z-Machine-Standard

2. **Z-Machine Standards Document 1.0** (baseline)  
   https://inform-fiction.org/zmachine/standards/z1point0/  
   IF Archive: https://ifarchive.org/if-archive/infocom/interpreters/specification/ZSpec10.zip  
   **Quality:** Historical baseline; prefer 1.1 for new work.

3. **ZSpec11.txt** (delta / proposal text for 1.1)  
   https://ifarchive.org/if-archive/infocom/interpreters/specification/ZSpec11.txt  
   **Quality:** Excellent for seeing *what* 1.1 changed (operand eval order, indirect stack ops, shift limits, Blorb/Quetzal recommendations, etc.).

4. **Quetzal 1.4** — Martin Frost  
   https://ifarchive.org/if-archive/infocom/interpreters/specification/savefile_14.txt  
   **Quality:** Authoritative save format. Defines catch cookie as **frame count**; dummy top-level frame for non-V6; `IFhd`/`CMem`/`UMem`/`Stks`.

5. **Blorb 2.0.5** — Andrew Plotkin / IFTF  
   HTML: https://eblong.com/zarf/blorb/Blorb-Spec.html  
   Home: https://eblong.com/zarf/blorb/  
   Maintained markdown: https://github.com/iftechfoundation/ifarchive-if-specs  
   IF Archive copy (may lag): `blorb_format.txt` under the specification directory.  
   **Quality:** Authoritative packaging. Covers `.blorb` / `.zblorb` / `.gblorb` / `.blb` / `.zlb` / `.glb`, Exec `ZCOD`, Z-specific RelN/Reso/APal/Loop chunks, Infocom V6 legacy graphics hints.

### Tier B — strong primary / historical

6. **IF Archive specification directory** (canonical file warehouse)  
   https://ifarchive.org/if-archive/infocom/interpreters/specification/  
   Includes Standards 0.2 tree, 1.0/1.1 zips, Quetzal, Blorb, mailing-list archives, Infocom ZIP specs, `blorb-infocom-extension.txt` (folded into Blorb ≥2.0).

7. **Infocom internal ZIP/EZIP/XZIP/YZIP specs**  
   https://ifarchive.org/if-archive/infocom/interpreters/specification/infocom-zip-specs.zip  
   **Quality:** Primary for Infocom *intent* and V6 oddities; must be reconciled against Standard 1.1 where they conflict.

8. **Standards Document Appendices C, D, F**  
   Resources, history, canonical Infocom release list — essential for “what existed.”

9. **Treaty of Babel**  
   https://babel.ifarchive.org/  
   Metadata / IFIDs; Blorb `IFmd` XML.

10. **Z-Machine mailing list archives** (1997–2002)  
    On IF Archive as `ZMachineArchive-*.zip` — primary discussion trail for how 1.0/1.1 consensus formed.

### Tier C — useful secondary (cite carefully)

11. **IFWiki** pages (*Z-machine versions*, *List of Z-machine interpreters*, *Blorb*) — good maps; Cloudflare often blocks automated fetch; verify against Tier A.  
12. **intfiction.org** specification threads — living errata discussion (e.g. undefined behavior, Standard update proposals).  
13. **Paul David Doherty Infocom fact sheet** — release archaeology (referenced heavily by App F).  
14. **Russotto Infocom Version List** — http://www.russotto.net/zplet/ivl.html — collector list; may disagree with App F on edge fossils.

### Explicitly superseded / incomplete “specs”

| Document | URL / location | Problem |
|----------|----------------|---------|
| Standard **0.2** | IF Archive `zspec02/` | Superseded by 1.0; known mistakes found while building Frotz/Zip2000 |
| **zmach06e** (*The Z-machine, And How To Emulate It*, Klooster rewrite of 0.2) | IF Archive under `zspec02/` | Author warns it may contradict the Spec — follow the Spec; unfinished “To Do” list |
| Informal Z-machine Newsletter / early correction notes | Historical | Folded into 1.0/1.1; do not use alone |
| Random blog “implement a Z-machine in an afternoon” guides | Various | Often V3-only, wrong stack/indirect rules, pre-1.1 |

---

## 4. Prior art inventory

Focus: usefulness as **behavioral reference** for clean-room work (read/compare), **not** as code to copy. License notes are approximate from project pages / IFWiki — **re-verify before linking**.

### 4.1 Major desktop / portable interpreters

#### Frotz family (Stefan Jokisch → Unix maintainer David Griffith)

- **Home:** https://davidgriffith.gitlab.io/frotz  
- **Canonical source:** https://gitlab.com/DavidGriffith/frotz (GitHub mirror deprecated)  
- **Coverage:** Claims Standards **1.1**; plays **all** Z-code including **V6**; curses / dumb / SDL UIs; sound via libao; graphics via SDL/X11.  
- **License:** GPL-2.0-or-later  
- **Clean-room value:** **Very high** as a battle-tested reference implementation and error-checking dial. Do not copy; use for behavioral comparison and regression oracles.  
- **Ports:** Many (Windows Frotz, dfrotz, etc.). Unix core is the reference lineage.

#### Bocfel (Chris Spiegel)

- **Home / docs:** https://cspiegel.github.io/bocfel/  
- **Source distribution:** https://bocfel.org (tarball; no public standalone git as of 2026-04 discussion); also vendored in Gargoyle: https://github.com/garglk/garglk (`terps/bocfel`)  
- **Coverage:** **Full 1–5, 7, 8**; **partial V6**. Glk + dumb UI; Unicode; Blorb; Quetzal; Beyond Zork font; multiple undo.  
- **License:** **MIT** (current; historically was GPL dual-license — confirm LICENSE file).  
- **Clean-room value:** **Excellent** modern C++ reference; default Z terp in Gargoyle. Strong for non-V6 completeness and careful edge cases. MIT is friendlier for reading adjacent to a clean-room project, but clean-room still means no code lifting.

#### Zoom (Andrew Hunter)

- **IF Archive:** https://ifarchive.org/if-archive/infocom/interpreters/zoom/  
- **GitHub:** https://github.com/Logicalshift/zoom  
- **Coverage:** Z-code **3–8** with **full V6** claimed (Standard ~1.1 draft era); also Glulx/TADS/Hugo plugin ecosystem historically.  
- **License:** LGPL-2.1  
- **Status:** Largely **unmaintained** (last notable 1.1.5 ~2011).  
- **Clean-room value:** Strong historical V6/UI reference; less ideal as living oracle than Frotz/Bocfel.

#### Nitfol (Evin Robertson)

- Glk-based; historically strong V1–8 including V6; Quetzal.  
- **License:** GPL-3 (per IFWiki)  
- **Status:** Unmaintained (~2008).  
- **Clean-room value:** Historical; Czech test suite affiliation (Robertson). Prefer Frotz/Bocfel for active comparison.

#### Jzip (John Holder et al., Zip lineage)

- Enhanced Zip descendant; Quetzal patches historically important.  
- Older; still appears in archives.  
- **Clean-room value:** Moderate historical; Zip stack-limit folklore (1024 words) shows up in Quetzal §4.8 discussions.

#### ZLR, Fizmo, Infuse, Aimfiz, etc.

- Smaller / niche terps. Useful only if targeting a specific quirk. See IFWiki list: https://www.ifwiki.org/List_of_Z-machine_interpreters

### 4.2 Web / JS interpreters

#### ZVM / ifvms.js (Dannii Willis)

- **Repo:** https://github.com/curiousdannii/ifvms.js  
- **License:** MIT  
- **Coverage:** Modern Z-machine for web/console (`zvm` npm); used by **Parchment** and **Lectrote**. Strong on V5/V8-class games; **not** a V6 graphics terp. Historical release notes emphasize adding V4; treat full V1–2/V6 as unverified without testing.  
- **Clean-room value:** High for JS architecture ideas and test harness (`make` runs tests); MIT.

#### Parchment (Dannii Willis)

- **Repo:** https://github.com/curiousdannii/parchment  
- **Site:** https://iplayif.com  
- **License:** MIT (aggregates components; some upstream licenses differ — Bocfel wasm path etc.)  
- **Role:** Multi-format web player; Z-code via ZVM (and related). Excellent **packaging** reference for Android WebView strategy, not a second VM to reimplement.

#### Quixe (Andrew Plotkin) — **not Z-machine**

- **Repo:** https://github.com/erkyrath/quixe  
- **Fact:** Quixe is a **Glulx** VM in JavaScript.  
- **quendor note:** Listed in the research ask; include only as **adjacent IF tech** (Glulx/Blorb/GlkOte). **Do not** treat as Z-machine prior art.

#### Gnusto (historical)

- Second-generation JS Z-machine; largely superseded by ZVM. Historical interest only.

### 4.3 Multi-format shells (host the Z core)

| Project | Notes | License (approx.) |
|---------|-------|-------------------|
| **Gargoyle** | https://github.com/garglk/garglk — Bocfel as default Z terp; Glk rendering focus | Gargoyle/Glk mix; Bocfel MIT |
| **Lectrote** | https://github.com/erkyrath/lectrote — Electron; embeds Quixe + ifvms | MIT-oriented stack |
| **Spatterlight / Windows Frotz / etc.** | Platform UIs over known cores | Varies |

### 4.4 Android interpreters (platform prior art for quendor Android)

| App / project | Status | Notes |
|---------------|--------|-------|
| **Fabularium** | Best-known FOSS multi-format Android player | https://github.com/tccowper/fabularium — Glk on Android; F-Droid: https://f-droid.org/packages/io.davidar.fabularium/ |
| **Fictionarium** | Successor effort to Fabularium | Community discussion: https://intfiction.org/t/fictionarium-successor-to-fabularium/69302 — Android storage policy pain |
| **Twisty** | Early Google Android sample; **unmaintained** | Historical only |
| **Text Fiction, Hunky Punk / Son of Hunky Punk, Thunderword, JFrotz, ZMPP, AndroidIF** | Mostly abandoned / Play Store bitrot | Cautionary: Play maintenance is the hard part |
| **Parchment in browser / WebView** | Recommended by maintainers for “just works on Android 14” | https://intfiction.org/t/stable-z-machine-interpreter-for-android-14/69979 |

**Implication for quendor:** Android success = **shared core + maintained file access UI**, not another abandoned wrapper around Frotz. Fabularium’s Glk-on-Android approach and Parchment’s web approach are the two viable prior patterns.

### 4.5 Tooling (not interpreters, but essential prior art)

| Tool | Role | URL |
|------|------|-----|
| **Ztools** (txd, infodump, check, …) Mark Howell / Matthew Russotto | Disassemble V1–8; dump objects/dict/grammar | IF Archive interpreters/tools lineage |
| **Inform 6 / 7** | Primary modern compilers targeting Z | https://ganelson.github.io/inform/ ; Inform 6 still emits `.z3`–`.z8` |
| **ZILF** | Modern ZIL → Z-code | Community ZIL revival |
| **Inblorb / cBlorb / perlBlorb** | Build `.zblorb` | Inform toolchain |
| **blorbtool.py / BlorbTool** | Inspect Blorbs | Linked from https://eblong.com/zarf/blorb/ |
| **Blorblib 1.0.2** | Old C Blorb reader | Stale vs Blorb 2.0.5 — use carefully |

---

## 5. Spec conflicts / known errors in secondary sources

### 5.1 Standard 1.0 vs 1.1 (real deltas — implement 1.1)

From `ZSpec11.txt` and the merged 1.1 text:

- Operand evaluation **left-to-right** (matters for `sp`).
- Indirect variable ops (`inc`/`dec`/`load`/`store`/`pull`/…): reference to stack pointer **reads/writes in place** — does **not** push/pull.
- `art_shift` / `log_shift` places operand **−15…+15** or **undefined**.
- Font 2 (picture font) — Standard interpreters return 0; do not implement Infocom mythic font 2.
- Colour expansions, V6 backing-store hints, optional silent save/restore operands, `set_font` operand reinstatement.
- Recommend Quetzal **1.4** and Blorb packaging clarity.

### 5.2 Residual ambiguities / errata (Standard text still imperfect)

Tracked publicly, e.g.:

- https://intfiction.org/t/updating-the-z-machine-standard-documents/64519  
- https://intfiction.org/t/z-machine-undefined-behavior/44990  
- IFTF compare tree: https://github.com/iftechfoundation/Z-Machine-Standard  

Examples of ongoing issues:

- Exact legality of **catch/throw/print/read** inside various interrupt kinds.
- Confusing “interrupted” wording on `read` (preloaded input vs true interrupts).
- `sound_effect` wording vs §9 music/sample taxonomy.
- Whether VAR forms of most 2OPs may take ≠2 operands (community consensus: only `je` / `set_colour` are special).
- Catch value portability: **Quetzal mandates frame-count**; interpreters that invent other cookies break cross-terp saves.

### 5.3 Quetzal PC save semantics

Quetzal §5.8 documents that **earlier Quetzal drafts disagreed** with what Zip patches actually did; **1.4 matches the Zip-patch behavior** (PC points at branch bytes on V3−, or store-result byte on V4+). Secondary “how to save” blogs sometimes still describe the rejected draft.

### 5.4 Blorb vs Z-Spec sound overlap

Blorb explicitly **amends** Z-Spec 9.4.2: samples and music are separate channels (sample interrupts sample, music interrupts music). This is a **documented variance** depending on resource format — ugly but authoritative in Blorb 2.0.5.

### 5.5 Secondary-source errors to watch

| Folklore / secondary claim | Correction |
|----------------------------|------------|
| “Only implement V3” guides presented as complete Z-machine | Incomplete for quendor scope (explicitly **not** V3-only) |
| “V7 doesn’t exist” | Exists; rare |
| “Quixe plays Z-code” | **False** — Glulx only |
| “Standards Document is Infocom’s spec” | **False** — reverse-engineered community Standard |
| Counting V1 files as exactly two / exactly one without citing App F vs Russotto | Cite both; App F is conservative |
| Using Klooster zmach06e or 0.2 as current | Superseded |
| Assuming Infocom V6 files are portable across platforms | **False** — App F platform matrix |
| “Checksum always present” | Early V1/V2 may lack checksum; Quetzal says compute if missing |
| Filename `.zip` = compressed archive | Ambiguous; Infocom used `.zip` for story data |

### 5.6 Infocom interpreters vs Standard

Preface: Infocom’s shipped interpreters **do not conform** to the Standard (bugs + Inform format drift). A clean-room that perfectly mimics one Infocom ternary may **fail** Czech/Praxix or Inform games. **Prefer Standard + modern test suites**; use Infocom ZIP docs only to understand V6/platform mess.

---

## 6. Recommended primary sources for clean-room work (ordered)

1. **Standards Document 1.1 (HTML)** — daily bible  
   https://inform-fiction.org/zmachine/standards/z1point1/
2. **ZSpec11.txt** — read once for delta mindset  
   https://ifarchive.org/if-archive/infocom/interpreters/specification/ZSpec11.txt
3. **Quetzal 1.4** — design the call stack to match from day one  
   https://ifarchive.org/if-archive/infocom/interpreters/specification/savefile_14.txt
4. **Blorb 2.0.5** — loader must unwrap `ZCOD` Exec; ignore multimedia initially if needed  
   https://eblong.com/zarf/blorb/Blorb-Spec.html
5. **IFTF Blorb + related specs repo** — track edits  
   https://github.com/iftechfoundation/ifarchive-if-specs
6. **IFTF Z-Machine-Standard GitHub** — proposed clarifications  
   https://github.com/iftechfoundation/Z-Machine-Standard
7. **Infocom ZIP specs zip** — V6 / historical only  
   https://ifarchive.org/if-archive/infocom/interpreters/specification/infocom-zip-specs.zip
8. **Behavioral oracles (read-only comparison):** Bocfel (MIT) + Frotz (GPL) + ZVM tests  
9. **Babel** — when adding library metadata  
   https://babel.ifarchive.org/

**Suggested reading order for implementers:** §1 header → memory map → instruction encoding → stacked routines → objects/properties → text/ZSCii → screen model for target versions → save/Quetzal → Blorb load → V6 last.

---

## 7. Suggested public test corpora (no Infocom commercial binaries)

### 7.1 Compliance / unit-test story files (prefer these)

All under IF Archive tools directory unless noted:

| Suite | Purpose | URL |
|-------|---------|-----|
| **Czech 0.8** | Broad Standards 1.0 (+ some 1.1 draft) compliance | https://ifarchive.org/if-archive/infocom/interpreters/tools/czech_0_8.zip |
| **Praxix** | Thorough general unit tests (Plotkin / Willis); better than Czech for V5+ | https://ifarchive.org/if-archive/infocom/interpreters/tools/praxix.zip |
| **TerpEtude** | I/O-focused exerciser | https://ifarchive.org/if-archive/infocom/interpreters/tools/etude.tar.Z |
| **strictz** | Error-checking strictness | https://ifarchive.org/if-archive/infocom/interpreters/tools/strictz.z5 (+ `.inf`) |
| **Unicode test** (David Kinder) | Unicode I/O | Cited in Standards App C; locate under IF Archive / interpreter tests |

Standards App C index of tests:  
https://www.inform-fiction.org/zmachine/standards/z1point1/appc.html

### 7.2 Public non-Infocom games (integration / soak tests)

| Corpus | Why | URL |
|--------|-----|-----|
| **IF Archive `games/zcode`** | Large set of **non-Infocom** Inform/etc. `.z*` files | https://www.ifarchive.org/indexes/if-archive/games/zcode/ |
| **Advent / Colossal Cave ports** | Multi-version matrix (`.z3` `.z5` `.z6` `.z8`) without Infocom IP | Same directory (`advent.z3`, `Advent.z5`, `advent.z6`, `advent.z8`, …) |
| **Cloak of Darkness** (Inform) | Minimal cross-system demo | IFWiki / Roger Firth lineage; Inform sources widely mirrored |
| **Scott Adams → Inform `.z5` sets** | Many small V5 files | https://www.ifarchive.org/if-archive/scott-adams/games/zcode/ |
| **Mysterious Adventures `.z6` + Blorb** | V6 + Blorb graphics without Infocom | `mysterious_z6_blorb.zip` in Scott Adams zcode area |
| **Blorb demos** | e.g. sensory.blb via BlorbTool | https://eblong.com/zarf/blorb/ |
| **ifvms.js test suite** | Automable JS VM tests | https://github.com/curiousdannii/ifvms.js |

### 7.3 Explicitly out of scope for quendor storage

- Commercial Infocom anthologies / `.dat` dumps / “Lost Treasures” extractions story files.
- Collector-only V1/V2 fossils not clearly licensed for redistribution.
- Beta Infocom curios of unclear rights (e.g. German *Zork I*) — Standard mentions them; **do not store**.

**Allowed grey-area mentioned by Standard App C:** advertising samplers and Mini-Zork have historically been treated as redistributable — still **verify current rights** before adding to CI; when in doubt, omit.

### 7.4 Compiler-generated fixtures

Generate your own with Inform 6 (`-v3` … `-v8`) and ZILF for deterministic fixtures under quendor’s license. This is the safest long-term corpus.

---

## 8. Gaps / open questions for human judgment

1. **V6 commitment level**  
   Full V6 (pictures, mouse, platform quirks, adaptive palettes, Blorb Reso/APal) is a large fraction of total effort. Bocfel’s “partial V6” may be the pragmatic shared-core target for v1 of quendor. Decide: **omit / partial / full**.

2. **Standard 1.1 vs IFTF unreleased clarifications**  
   Should quendor track only published 1.1, or also cherry-pick consensus fixes from https://github.com/iftechfoundation/Z-Machine-Standard and intfiction threads? Needs a written policy.

3. **Undefined behavior policy**  
   Crash vs diagnose vs “match Frotz/Bocfel.” Strict Z vs permissive classic Infocom bugs. Affects Praxix tests marked unspecified.

4. **V1/V2 support**  
   Almost no legal public story files. Implement for completeness (cheap if V3 done carefully) or explicitly defer?

5. **V7 support**  
   Cheap if V5+packed offsets done; still worth a CI fixture even if no famous games use it.

6. **Android delivery architecture**  
   Native shared library + Kotlin UI vs Glk port (Fabularium pattern) vs WebView/Parchment. Maintenance and Play storage rules dominate.

7. **Quetzal mandatory?**  
   Not required by Standard; effectively required for players. Recommend yes; align stack frames to Quetzal early.

8. **Sound/music channel split**  
   Follow Blorb’s amendment even when not using Blorb? Affects Lurking Horror / Sherlock class tests if ever run legally.

9. **Infocom sampler/Mini-Zork in CI**  
   Legal comfort level — human/legal call.

10. **License contamination**  
    Reading GPL Frotz while writing MIT/Apache clean-room: process controls (who may view what, clean-room attorneys, oracle-only binaries without source on build machines).

11. **Existing “Quendor” name collision**  
    Public GitHub `jeffnyman/zifmia` references a Quendor interpreter project and test corpus. Coordinate naming / trademarks / confusion with `jeremytieman/quendor`.

12. **Glulx**  
    Out of scope for this brief, but Inform 7’s default large-game path is Glulx. Confirm quendor is Z-only long-term.

---

## Appendix A — Packaging cheat sheet (Blorb / extensions)

| Extension | Meaning |
|-----------|---------|
| `.z1` … `.z8` | Bare story file, version = suffix (convention) |
| `.blorb` / `.blb` | Generic Blorb |
| `.zblorb` / `.zlb` | Blorb containing Z-code Exec |
| `.gblorb` / `.glb` | Blorb containing Glulx (out of scope) |
| MIME | `application/x-blorb` with profile `zcode` preferred over deprecated `application/x-blorb-zmachine` |

Minimum viable loader: parse IFF `FORM`/`IFRS`, read `RIdx`, find `Exec`/`ZCOD` (or accept bare story file), ignore other chunks until multimedia phase.

## Appendix B — Save cheat sheet (Quetzal)

- `FORM` / `IFZS`
- Required: `IFhd`, (`CMem` **or** `UMem`), `Stks`
- Catch cookie = number of frames
- Non-V6: dummy oldest frame
- Prefer writing Quetzal 1.4 always

## Appendix C — Key URLs (bookmark list)

```
https://inform-fiction.org/zmachine/standards/
https://inform-fiction.org/zmachine/standards/z1point1/
https://ifarchive.org/if-archive/infocom/interpreters/specification/
https://ifarchive.org/if-archive/infocom/interpreters/tools/
https://eblong.com/zarf/blorb/
https://github.com/iftechfoundation/ifarchive-if-specs
https://github.com/iftechfoundation/Z-Machine-Standard
https://babel.ifarchive.org/
https://davidgriffith.gitlab.io/frotz
https://cspiegel.github.io/bocfel/
https://github.com/curiousdannii/ifvms.js
https://github.com/curiousdannii/parchment
https://www.ifarchive.org/indexes/if-archive/games/zcode/
```

---

*End of research brief. Next planned deliverables: see `README.md`.*
