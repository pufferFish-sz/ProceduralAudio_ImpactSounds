# JAES paper outline: Special Issue on Audio for Extended Reality

Working document (started 2026-11-17). Submission deadline: **Monday
2026-11-30**. Category to pick in Editorial Manager: "Special Issue (Audio
for Extended Reality)". Paper type: research paper, 10 pages before
over-length charges (100 USD per extra page). Manuscript: LaTeX, `jaes.cls`.

This outline covers only what is finished and can be written as text now.
The section "Left out of this outline" lists what was left out and where it would go later.

## Format rules (from the JAES template, version 2026.11)

Main source: the journal's own LaTeX template, version 2026.11, which is
also its style guide. Second source: a published paper (T. Schmele and A.
Garriga, "Spatial Matrix Synthesis," J. Audio Eng. Soc., vol. 72, no. 4,
2024). Where the two disagree the template wins, because it is newer. The
author-guidelines web page still cannot be opened from here (bot check);
the template says to check that page for the latest rules.

What changed from the earlier notes:

| item | earlier note (2024 paper) | template 2026.11 |
|---|---|---|
| first section | 0 INTRODUCTION | **1 INTRODUCTION** |
| keywords | none | three to five, below the abstract |
| abstract length | about 120 words | 100 to 200 words |
| authors in a reference | unclear | up to five listed; six or more: first three, then "et al." |
| conference reference | "in Proceedings of the ... (City) (date)" | "in Proc. Int. Conf. ... (ACRONYM), pp. x–y, City, Country (date)" |
| DOI | after a period | after a comma, as a full https://doi.org/ link |
| web page or software | no pattern | Author, "Title," URL (accessed date) |
| section cross-reference | SEC. 3 | Sec. 3 |
| manuscript file | not stated | LaTeX only, with `jaes.cls` |

Submission
- LaTeX only. The first submission may be a PDF; the final one needs the
  LaTeX source, `jaes.cls`, figures and the `.bib` file.
- Template on Overleaf:
  https://www.overleaf.com/latex/templates/journal-of-the-audio-engineering-society-jaes-template/sbvwbwjptgts
- Page charges: no charge up to 10 pages for a Research Paper or
  Engineering Report (20 for a Review/Tutorial Paper); 100 USD for each
  page after that.
- Reviewers are anonymous. Before review, the editor checks relevance; one
  stated check is **whether earlier JAES articles are cited**. Without
  them, or without a written argument to the editor, a desk rejection is
  likely.
- From 2027-01-01 each submission names one of 16 thematic sections (see
  "Section category" below).
- Work must be original and unpublished. An extended conference paper
  needs at least 30 % new material and a different title.

Title
- Under 125 characters with spaces (recommended). Short title for the page
  header: 60 characters at most.
- The words "new" and "novel" are prohibited. Do not repeat a word.
- Avoid uncommon acronyms. Approved in titles: 3D, AES, AM, DFT, DNN, DSP,
  FFT, FM, HRTF, MIDI, MPEG, SNR, SPL, STFT.
- A Research Paper title should name the main application or advantage.

Abstract and keywords
- 100 to 200 words, one paragraph, no citations, no "ABSTRACT" heading.
- Order: motivation, problem, approach, results, implications, one or two
  sentences each.
- Three to five keywords, in alphabetical order, below the abstract. Use
  common terms (the template points to the IEEE Taxonomy). Do not repeat
  words from the title; use synonyms.

Sections
- Numbered 1, 1.1, 1.1.1, 2, ... Level 1 in capitals; lower levels in
  title case.
- First section "Introduction"; its last paragraph summarizes the rest of
  the paper. Last content section "Conclusion".
- The Conclusion reviews the main points and their relation to the state
  of the art, does not copy the abstract, adds no new results, and may end
  with future work.
- After the Conclusion, in this order: SUPPLEMENTAL MATERIAL (optional),
  ACKNOWLEDGMENT, REFERENCES (all numbered), appendixes (A.1, A.2, ...),
  THE AUTHORS.

Text
- No paragraph longer than 180 words, and no one-sentence paragraphs.
- Define each abbreviation and symbol at first use. Use an abbreviation
  only if it then appears at least three times. Approved without
  definition: ADC, AI, ANOVA, DAC, DAW, FIR, HDMI, IIR, I/O, MR, MUSHRA,
  THD, VR (and the title list above). "XR" is not on the list: spell out
  "extended reality" first.
- SI units with a non-breaking space ("44.1 kHz"); the `siunitx` package
  is recommended. Spell out counts of ten or fewer ("seven modes").
- Avoid footnotes, except for web links.
- Cross-references: "Sec. 2", "Eq. (2)", "Eqs. (1) and (2)", "Fig. 1",
  "Table 1"; the `cleveref` package is recommended.
- Third person ("the authors") and American spelling are what the
  published paper uses. The template does not state either as a rule;
  keep both, consistently.
- No trademark symbols. In the title and abstract, replace product names
  (FMOD, Unity, Wwise) with generic terms ("audio middleware", "game
  engine"). At first use in the body, a product name may carry a footnote
  naming its owner.
- A paper built on a product must stand on its scientific content, and
  "results of actual experiments or research should be included".

Equations
- All numbered. Each is part of its sentence, with punctuation.
- Variables in italics and explained at first use; function names (sin,
  tanh) upright; matrices bold.

Figures and tables (for when they are added)
- PNG or EPS; 82 mm wide for one column, 170 mm for two; smallest letters
  at least 1.5 mm high after scaling.
- Axis labels with units on both axes. Color is welcome, but curves must
  also differ in line type so that grayscale prints stay readable.
- Tables: short caption; best results in bold; no color or shading;
  numbers aligned on the decimal point.
- A graphical abstract is encouraged after acceptance: PNG, portrait, at
  least 600 pixels wide, no caption.

Supplemental material
- JAES does not host it. Audio examples and code go on an external public
  archive (the template's example is a Zenodo DOI), cited in a footnote,
  in the references, or in a short section after the Conclusion.

References
- Numbered in order of first appearance. The numbers in this outline will
  shift once the introduction is written.
- Titles in title case: capitalize every word except articles,
  conjunctions and prepositions shorter than four letters.
- Journal: authors, "Title," abbreviated journal, vol., no., pp. or
  article ID, (year month), DOI link. Example: `J. Audio Eng. Soc., vol.
  68, no. 11, pp. 910–925 (2020 Dec.), https://doi.org/10.17743/jaes.2020.0060`
- DOIs are expected for every reference that has one; a manuscript can be
  returned for missing DOIs. Lookup: http://www.crossref.org/guestquery/
- Book: Title (Publisher, City, Country, Year), then "2nd ed." if not the
  first.
- Conference: shortened name, no year in the name, optional acronym, pages
  (or 1–N), city, (year month), link. Example: `in Proc. Int. Conf.
  Acoustics, Speech and Signal Processing (ICASSP), pp. 2392–2396, New
  Orleans, LA (2017 Mar.), https://doi.org/...`
- AES convention paper: `in Proc. 147th Conv. Audio Eng. Soc., paper
  10287:1–10, New York, NY (2019 Oct.),` plus the AES E-Library link. Cite
  the journal version instead if one exists.
- Thesis: Title, Ph.D. thesis (or Master's thesis), University, City,
  Country (year month), link.
- Web page: Author or company, "Title," URL (accessed 6 Mar. 2026).
- Preprints (arXiv) are not accepted as evidence. Cite the published
  version.
- Approved abbreviations: Acoust., Colloq., Conf., Cong., Conv., Int., J.,
  Org., Proc., Q., Soc., Symp.; others follow the ISO 4 list
  (https://portal.issn.org/ltwa).

Authors
- Author line: name, AES membership grade and member number if a member,
  ORCID link (encouraged), email. First-page footnote for the
  corresponding author.
- Biographies are required: 150 words or less each (education,
  employment, research areas, memberships, awards), after the references.
  Photos are optional (300 dpi).

Use of AI tools (template Sec. 5)
- Spelling, grammar and formatting help needs no disclosure.
- Substantive drafting or generation of text, data or figures must be
  disclosed and justified, in a footnote or the acknowledgments: tool
  name, version, model, date of use, maker, and how it was used.
- AI-generated content cannot replace the authors' core intellectual
  contribution. The authors must verify everything, references included.
- This applies to this outline and to any text drafted with Claude.

---

## Working title

Each is under 125 characters (104, 103 and 96), repeats no content word
and names no product:
1. Real-Time Synthesis of Impact, Rolling, and Sliding Sounds From Object
   Descriptions for Extended Reality
2. Physically Based Contact Sound Synthesis for Games and Extended Reality
   Using Shape, Material, and Size
3. A Designer-Facing Modal Synthesis Plug-In for Contact Sounds in
   Interactive Virtual Environments

Short title (page header, 60 characters at most): Real-Time Contact Sound
Synthesis

## Abstract (one paragraph, no heading, 100–200 words, no citations)

Points to cover, in the template's order (third person, no product names):
- Motivation: in extended reality the user's hands produce contacts that
  sample libraries cannot cover (any object, any surface, any speed).
- Problem: published physical models need per-object precomputation or
  expose parameters a sound designer cannot use.
- Approach: modal synthesis with a separate exciter and resonator; every
  contact is two bodies sharing one force; bodies are described by Shape,
  Material, Size and Mount; pair behavior (hardness, effective mass,
  restitution) is calculated, so N bodies need N descriptions and no
  N × N preset matrix; levels come from a radiation model, not hand mixing.
- Results: a C++ core running in real time inside audio middleware and a
  game engine; numerical agreement with analytic results and a reference
  integrator; cost per voice.
- Implications: contact sound for any object pair from data the game
  already has.

## Keywords (three to five, alphabetical, no words from the title)

Candidates, to trim once the title is fixed: game audio; modal analysis;
physical modeling; procedural audio; virtual reality.

## Section category

One of the journal's 16 sections, chosen by where the main contribution
lies. Candidates: "Sound design" (12), "Interactive audio" (14), "Audio
processing" (1). The section descriptions are on the journal's website:
read them before choosing.

---

## 1 INTRODUCTION (about 0.75 page)

- Contact sounds (hits, rolling, sliding) carry most of the feedback when a
  user handles objects in XR. Sample playback repeats and cannot follow
  continuous motion.
- Procedural synthesis from physics events fixes this in principle, but
  published systems either need per-object precomputation (FEM, measured
  modes) or expose parameters a sound designer cannot use.
- Aim: a real-time model that a designer controls with everyday terms
  (shape, material, size, how it is held) and that the game drives with
  what the physics engine already knows (which bodies, impact speed, slide
  or roll speed).
- Contributions (three or four bullets):
  1. One body description for objects and floors; modes from closed-form
     geometry; material enters twice (damping and stiffness).
  2. A unified two-body contact: one force pulse drives both bodies; pair
     properties are calculated from the two descriptions.
  3. A radiation model that sets relative levels of object, floor, rolling
     and sliding physically.
  4. Real-time rolling and sliding exciters based on surface profiles, in a
     C++ core with FMOD and Unity integration.
- Closing paragraph: what each section covers ("Sec. 2 reviews ...,
  Sec. 3 describes ...").

## 2 RELATED WORK (about 1 page)

### 2.1 Modal Synthesis of Contact Sounds
- Analytic shapes and modal resonators [1]; FoleyAutomatic: impact, rolling
  and sliding from simulation [2]; modes from meshes [3]; budgeting for
  many objects [4].
- Limits of open-loop excitation: contact damping, micro-collisions [5];
  acceleration noise [6].
- Example-guided material parameters [7].

### 2.2 Contact Force Models
- Hunt–Crossley non-linear contact [8] applied to sound [9]; discretization
  schemes for the delay-free non-linearity [10]; the Sounding Object and
  the Sound Design Toolkit [11], [12].
- Deformable strikers in musical acoustics [13].

### 2.3 Rolling and Sliding
- Profile-reading ("needle") model [2]; rolling over a dilated profile
  [14]; texture-driven three-level surfaces [15]; elasto-plastic friction
  [16]; action–object synthesis by impact statistics [17]; non-linear
  scraper path with perceptual tests [18]; friction acoustics review [19].

### 2.4 The Ground and Radiated Level
- Ground as a sound source [20], [21]; radiation efficiency of plates [22],
  [23]; structure-borne sound [24].

### 2.5 Material Perception
- Decay parameter dominates material identification [25]. (One or two
  sentences: this is why one damping number per material is enough.)

### 2.6 Gap
- No published system combines closed-form bodies, calculated pair physics
  and physical levels behind designer-level controls in game middleware.

## 3 SOUND MODEL (about 3.5 pages, the core of the paper)

### 3.1 Overview
- Exciter–resonator split. The resonator is the body; the exciter is the
  contact force. Impact, rolling and sliding differ only in the exciter.
- Source: README "Signal model"; `formulas_explained.md` central idea.

### 3.2 Resonator: Modal Bank
- Each mode is a damped oscillator (frequency, decay, gain). Exact-pole
  discretization.
- Check to quote: analytic vs measured decay error below 0.1 %.
- Source: `formulas_explained.md` Stage 1; `core/modal_bank.py`.

### 3.3 Modes From Geometry
- Closed forms: free-free beam (sticks, planks), simply supported plate
  (panels, floors, box bottoms), free-edge disc, solid sphere (Lamb).
- Scaling: for a geometrically similar solid, f ∝ (1/L)·√(E/ρ), so Size and
  Material are live controls at no cost.
- Source: `archetypes.md` §2; `core/shapes.py`. Citations [26]–[30].

### 3.4 Material
- Damping: one loss number per material (tan φ) gives per-mode decay [25].
- Stiffness: E, ρ and ν set pitch scale and contact hardness. Material
  therefore enters twice.
- Source: `formulas_explained.md` Stage 2A.

### 3.5 Impact Exciter
- Hunt–Crossley force from striker mass, speed and stiffness; force clamped
  at zero (no adhesion).
- Hardness from Hertz theory: k = 4/3·E*·√R, from the two materials and the
  local radius, so the designer never types k [31].
- Behavior: harder and faster hits give shorter pulses and brighter sound.
- Source: `formulas_explained.md` Stage 2B, 2C; `core/impact.py`.

### 3.6 Two-Body Contact
- Every hit is two bodies sharing one force; a floor is the other body. No
  "is it ground?" branch.
- Pair rules: effective mass m₁m₂/(m₁+m₂) or strike mass against a fixed
  body; restitution of the lossier material; contact damping.
- Mount (Free, Held, Resting, Built-in) changes damping, recoil and whether
  the rigid-body click is made.
- Source: `plugin_body_design.md` §1.2–1.4; `core/contact.py`;
  `two_body_impact_related_work.md` for precedent [3], [4] and limits [5].

### 3.7 Radiation and Level
- Each body's vibration is converted to pressure at the listener through a
  radiation efficiency (compact body; plate after Maidanik) [22], [23].
- Modal powers add (per-mode sign), radiation damping, and the forced
  radiation of a point-driven plate [24].
- Result to quote: radiated sound is 12 % of the floor's vibration energy
  in the reference impact, inside the physical limit; relative levels of
  impact, rolling and sliding need no hand trim.
- Slab vs panel: a concrete slab is a real source for small hard strikers
  [20]; modes kept to 6 kHz stay within 1 dB of the full plate.
- Source: `rolling_sliding_vs_recordings.md` §12; `plugin_body_design.md`
  §1.5; `core/radiation.py`.

### 3.8 Rolling Exciter
- The object rides the circle-dilated surface profile [2], [14], averaged
  over the Hertz contact width; it also carries its own rim profile
  (combined roughness) [32].
- One vertical degree of freedom with a Hertz law and gravity; lift-off and
  landing come from the same equation. Kelvin–Voigt damping with a
  per-surface micro-restitution replaces Hunt–Crossley at micro-landings.
- Source: `rolling_sliding_vs_recordings.md` §4 "Rolling"; `core/rolling.py`.

### 3.9 Sliding Exciter
- Surface-profile model: a flat face rides N independent asperity tracks,
  each with its own contact size; curvature-limited path and micro-collision
  terms after [18]; contact damping added to the slider's modes while it
  lies on the surface.
- Source: `sliding_sound_literature.md` §2.6, §3–4;
  `rolling_sliding_vs_recordings.md` §4 "Sliding"; `core/slide_profile.py`.

## 4 DESIGNER CONTROLS (about 0.75 page)

- Body description: Shape, Material, Size, Thickness, Mount, Hit position,
  Finish. Size follows physics (double the size of a solid: half the pitch,
  eight times the mass).
- Target options: set here, same as object, from game.
- Game side: a component per collider; size from collider bounds; each
  contact message carries the target, speed and sample offset.
- Source: `plugin_body_design.md` §1.2, §1.6, §1.7.

## 5 REAL-TIME IMPLEMENTATION (about 1 page)

- C++17 core with no dependencies; Python prototype kept as the reference.
- Audio-rate implicit trapezoidal solver for the contact non-linearity [10].
- Rolling at 4–16× and sliding at 4× oversampling with decimation.
- Parameter changes apply at the next contact; roll and slide crossfade.
- FMOD sound module; Unity plug-in and demo scene driven by engine physics.
- Source: `cpp/README.md`; `cpp_plugin_design.md` §1–3, §5.

## 6 VERIFICATION (about 1 page, text only for now)

- Integrator: implicit scheme vs RK4 reference: contact time within about
  6 %, spectral centroid equal; stable for k = 10⁵ to 10¹² at 44.1 kHz.
- Port: C++ vs Python golden tests 18/18; C++ unit and real-time tests
  18/18.
- Real-time behavior: bit-identical output for 64- and 512-sample blocks;
  a warm voice starts in the first mix block.
- Cost per voice: ball drop about 6 % of a core, rolling about 8 %, box
  drag about 16 %.
- Energy: impulse conserved in the two-body contact; radiated fraction
  within the physical limit (Sec. 3.7).
- Source: README status table; `cpp/README.md`; `cpp_plugin_design.md` §7.

## 7 DISCUSSION AND LIMITATIONS (about 0.5 page)

- Open-loop coupling: no mutual damping during sustained contact [5].
- Shapes limited to closed-form primitives; compact solids (bricks, rocks)
  are approximations.
- Per-voice cost is high for dense scenes; shared surface voice and SIMD
  are not done.
- Per-mode sign stands in for the real radiation pattern at an unknown
  listener position.
- No perceptual validation yet (see "Left out of this outline").

## 8 CONCLUSION (about 0.25 page)

- Main points and how they relate to the state of the art, in three or
  four sentences. No new results, and not a copy of the abstract.
- Last paragraph, future work: listening tests, calibrated recordings,
  granular and grass surfaces, Wwise and Unreal targets, hybrid modal +
  statistical slab.

## 9 SUPPLEMENTAL MATERIAL

- One sentence with a link to audio examples and the source code on a
  public archive (for example Zenodo, which gives a DOI). To do: choose
  the renders from `proto/renders/scenes/` and upload them.

## 10 ACKNOWLEDGMENT

- Advisor, funding if any, anyone who read the manuscript.
- AI-use disclosure, if any text was drafted with an AI tool (see "Use of
  AI tools" above).

## 11 REFERENCES

- List below, to be renumbered in order of first citation.

## Appendix (optional, after the references)

- Numbered A.1, A.2, ... Possible use: the closed-form mode formulas, if
  Sec. 3.3 runs long.

## THE AUTHORS (unnumbered)

- One biography of 150 words or less per author; photo optional.

---

## Left out of this outline

| left out | why | where it goes later |
|---|---|---|
| Own Foley recordings and their analysis | not recorded yet | Sec. 6, new subsection "Comparison With Recordings" |
| Library-recording comparison (LTAS distance, texture statistics) | presets need re-fitting after the radiation fix; needs tables | same subsection |
| Perceptual evaluation (material identification, realism) | not run; protocol is a draft | new Sec. 7 "Perceptual Evaluation", refs [25], [33] |
| Grass, gravel, dirt, footsteps | Python only; grass unchecked against recordings | future work, or Sec. 3.10 |
| Wwise and Unreal | not built | future work |
| All figures and tables | by request | signal-flow diagram (Sec. 3.1); spectrograms (Sec. 3.5–3.9); body and pair-rule tables (Sec. 3.3, 3.6, 4); plug-in screenshot (Sec. 4); cost and test tables (Sec. 6) |

---

## References involved

**Superseded on 2026-11-17 by `paper/references.bib`**, where every entry
with a DOI was checked against its CrossRef record. The list below is the
earlier working list and still carries unverified details.

Written in the template's reference style (see "Format rules"). Still
missing from most entries: the **month** in the date, and the **DOI**
where one exists and is not shown. The journal can return a manuscript
for missing DOIs.

Status: ✔ = full details already in the project docs; ◇ = details from
memory or marked unverified in the docs; open the source before citing.

**Needed and not yet in the list: earlier JAES articles.** The editor's
relevance check looks for them. Two candidates, both from memory and to be
verified in the AES E-Library:
- ◇ D. Menexopoulos, P. Pestana, and J. D. Reiss, "The State of the Art in Procedural Audio," J. Audio Eng. Soc., vol. 71, no. 12 (2023).
- ◇ R. Selfridge, D. Moffat, E. J. Avital, and J. D. Reiss, "Creating Real-Time Aeroacoustic Sound Effects Using Physically Informed Models," J. Audio Eng. Soc., vol. 66, no. 7/8 (2018).
- Also search the E-Library for JAES papers on modal synthesis, impact or footstep sound synthesis, and audio for virtual reality.

Modal synthesis and contact sound
- [1] ✔ K. van den Doel and D. K. Pai, "The Sounds of Physical Shapes," Presence: Teleoperators Virtual Environ., vol. 7, no. 4, pp. 382–395 (1998), https://doi.org/10.1162/105474698565794
- [2] ✔ K. van den Doel, P. G. Kry, and D. K. Pai, "FoleyAutomatic: Physically-Based Sound Effects for Interactive Simulation and Animation," in Proc. Annu. Conf. Computer Graphics and Interactive Techniques (SIGGRAPH), pp. 537–544, Los Angeles, CA (2001), https://doi.org/10.1145/383259.383322
- [3] ✔ J. F. O'Brien, C. Shen, and C. M. Gatchalian, "Synthesizing Sounds From Rigid-Body Simulations," in Proc. ACM SIGGRAPH/Eurographics Symp. Computer Animation (SCA) (2002). Pages and city to add.
- [4] ✔ N. Raghuvanshi and M. C. Lin, "Interactive Sound Synthesis for Large Scale Environments," in Proc. Symp. Interactive 3D Graphics and Games (I3D) (2006). Pages and city to add.
- [5] ✔ C. Zheng and D. L. James, "Toward High-Quality Modal Contact Sound," ACM Trans. Graph., vol. 30, no. 4 (2011). Article ID and pages to add.
- [6] ✔ J. N. Chadwick, C. Zheng, and D. L. James, "Precomputed Acceleration Noise for Improved Rigid-Body Sound," ACM Trans. Graph., vol. 31, no. 4 (2012). Article ID and pages to add.
- [7] ✔ Z. Ren, H. Yeh, and M. C. Lin, "Example-Guided Physically Based Modal Sound Synthesis," ACM Trans. Graph., vol. 32, no. 1 (2013), https://doi.org/10.1145/2421636.2421637 Article ID and pages to add.

Contact force
- [8] ◇ K. H. Hunt and F. R. E. Crossley, "Coefficient of Restitution Interpreted as Damping in Vibroimpact," J. Appl. Mech., vol. 42, no. 2, pp. 440–445 (1975).
- [9] ✔ F. Avanzini and D. Rocchesso, "Modeling Collision Sounds: Non-Linear Contact Force," in Proc. COST G-6 Conf. Digital Audio Effects (DAFx), Limerick, Ireland (2001). Pages to add.
- [10] ◇ S. Papetti, F. Avanzini, and D. Rocchesso, "Numerical Methods for a Nonlinear Impact Model: A Comparative Study With Closed-Form Corrections," IEEE Trans. Audio Speech Lang. Process., vol. 19, no. 7, pp. 2146–2158 (2011).
- [11] ◇ D. Rocchesso and F. Fontana (Eds.), The Sounding Object (Mondo Estremo, Florence, Italy, 2003). Publisher to check.
- [12] ◇ Sound Design Toolkit (Rocchesso, Baldan, Delle Monache et al.): find the peer-reviewed paper to cite, not the API page.
- [13] ◇ A. Chaigne and V. Doutaut, "Numerical Simulations of Xylophones. I. Time-Domain Modeling of the Vibrating Bars," J. Acoust. Soc. Am., vol. 101, no. 1, pp. 539–557 (1997).
- [31] ◇ K. L. Johnson, Contact Mechanics (Cambridge University Press, Cambridge, UK, 1985). For the Hertz stiffness.
- ◇ P. Flores, M. Machado, M. T. Silva, and J. M. Martins, "On the Continuous Contact Force Models for Soft Materials in Multibody Dynamics," Multibody Syst. Dyn., vol. 25, pp. 357–375 (2011). Only if the contact-damping rule of `plugin_body_design.md` §3.2 is described.

Rolling and sliding
- [14] ◇ M. Rath and D. Rocchesso, "Continuous Sonic Feedback From a Rolling Ball," IEEE Multimedia, vol. 12, no. 2, pp. 60–69 (2005).
- [15] ✔ Z. Ren, H. Yeh, and M. C. Lin, "Synthesizing Contact Sounds Between Textured Models," in Proc. IEEE Virtual Reality Conf. (VR) (2010). Pages and city to add.
- [16] ◇ F. Avanzini, S. Serafin, and D. Rocchesso, "Interactive Simulation of Rigid Body Interaction With Friction-Induced Sound Generation," IEEE Trans. Speech Audio Process., vol. 13, no. 5, pp. 1073–1081 (2005).
- [17] ◇ S. Conan, E. Thoret, M. Aramaki, et al., "An Intuitive Synthesizer of Continuous-Interaction Sounds: Rubbing, Scratching, and Rolling," Comput. Music J., vol. 38, no. 4, pp. 24–37 (2014). Seven authors, so three and "et al.".
- [18] ✔ V. Agarwal, M. Cusimano, J. Traer, and J. McDermott, "Object-Based Synthesis of Scraping and Rolling Sounds Based on Non-Linear Physical Constraints," in Proc. Int. Conf. Digital Audio Effects (DAFx), Vienna, Austria (2021). Pages to add. Cite this version, not the arXiv preprint.
- [19] ◇ A. Akay, "Acoustics of Friction," J. Acoust. Soc. Am., vol. 111, no. 4, pp. 1525–1548 (2002).
- [32] ◇ D. Thompson, Railway Noise and Vibration: Mechanisms, Modelling and Means of Control (Elsevier, Oxford, UK, 2009). For combined roughness.

Ground and radiation
- [20] ✔ A. Qu and D. L. James, "On the Impact of Ground Sound," in Proc. Int. Conf. Digital Audio Effects (DAFx), Birmingham, UK (2019). Pages to add.
- [21] ✔ A. Qu, Computer Methods for Collision Processing: From Sound to Topology, Ph.D. thesis, Stanford University, Stanford, CA (2021). Optional.
- [22] ◇ G. Maidanik, "Response of Ribbed Panels to Reverberant Acoustic Fields," J. Acoust. Soc. Am., vol. 34, no. 6, pp. 809–826 (1962). The docs took the formula from a secondary source whose text was garbled: check the original.
- [23] ◇ C. H. Oppenheimer and S. Dubowsky, "A Radiation Efficiency for Unbaffled Plates With Experimental Validation," J. Sound Vib., vol. 199, no. 3, pp. 473–489 (1997).
- [24] ◇ L. Cremer and M. Heckl, Structure-Borne Sound (Springer, Berlin, Germany, 1988), 2nd ed.

Shapes and modes
- [26] ✔ A. W. Leissa, Vibration of Plates, NASA SP-160 (NASA, Washington, DC, 1969).
- [27] ◇ H. Lamb, "On the Vibrations of an Elastic Sphere," Proc. Lond. Math. Soc., vol. s1-13, no. 1, pp. 189–212 (1882).
- [28] ◇ R. D. Blevins, Formulas for Natural Frequency and Mode Shape. Publisher, edition and year to add.
- [29] ◇ N. H. Fletcher and T. D. Rossing, The Physics of Musical Instruments (Springer, New York, NY, 1998), 2nd ed.
- [30] ✔ M. Malison and Y. Sompornjaroensuk, "Numerical Finite Element Determination on Free Transverse Vibrations of Circular Plates," Eng. Trans., vol. 18, no. 1 (2015). Pages to add. Only if the disc is described.

Perception
- [25] ✔ R. L. Klatzky, D. K. Pai, and E. P. Krotkov, "Perception of Material From Contact Sounds," Presence: Teleoperators Virtual Environ., vol. 9, no. 4, pp. 399–410 (2000), https://doi.org/10.1162/105474600566907
- [33] ✔ L. Turchet, "Footstep Sounds Synthesis: Design, Implementation, and Evaluation of Foot–Floor Interactions, Surface Materials, Shoe Types, and Walkers' Features," Appl. Acoust., vol. 107, pp. 46–68 (2016), https://doi.org/10.1016/j.apacoust.2015.05.013 Only once the evaluation or footsteps are in.

Software (web-page style; a footnote is also allowed for web links)
- Firelight Technologies, "FMOD Plug-in API Reference: DSP," https://www.fmod.com/docs/2.03/api/plugin-api-dsp.html (accessed: add date).
- Unity Technologies, "Physics.ContactEvent," https://docs.unity3d.com/ScriptReference/Physics.ContactEvent.html (accessed: add date).

Not in the project notes yet, worth adding
- A source for procedural audio in games, for example A. Farnell, Designing Sound (MIT Press, Cambridge, MA, 2010).
- One or two sources for the introduction on why contact sound matters for presence and object handling, for example M. Geronazzo and S. Serafin (Eds.), Sonic Interactions in Virtual Environments (Springer, Cham, Switzerland, 2023).
- Left out with the granular layer: P. R. Cook, "Physically Informed Sonic Modeling (PhISM): Synthesis of Percussive Sounds," Comput. Music J., vol. 21, no. 3, pp. 38–49 (1997).
