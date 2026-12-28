# Referencia de la CLI

Generado por `.claude/skills/baterias-composer/scripts/cli_reference.py` desde `src-ui-wx/xLightsApp.cpp`. No lo edites a mano.

Con `-s <carpeta>` la carpeta tiene que ser una **copia con los controladores inactivos**. Códigos de salida habituales: 0 bien, 1 fallo, 2 rechazado, 3 cancelado.

## Acciones (22)

| Opción | Qué hace |
|---|---|
| `--composer-validate` | internal test: check a sequence (and --fseq) against a show (-s) with all controllers inactive, and exit |
| `--composer-writer-spec` | with --composer-validate: expect the sequence --composer-writer-test writes |
| `--composer-analyze-song` <v> | internal tool: analyze this audio file with no window, writing --out (default: next to the audio), and exit |
| `--composer-analyzer-bench` | internal test: time the analyzer on synthetic songs written under --out, and exit |
| `--composer-review` | internal tool: apply --decisions <file> to the review of --sequence <xsq> in the show (-s), with the storyboard of --report <folder>; learn from it and write the next corrections to --out <file>; never approves a show |
| `--composer-media-eval` | internal tool: analyse the --media-folders of the show (-s) with --vision-model, twice to time the cache, and write a validation set and its metrics (from --labels <file> when given) under --out; then exit |
| `--composer-model-capabilities` | internal tool: write the roles and capabilities of a show (-s) with all controllers inactive to --out <file>.json, and exit |
| `--composer-generate` <v> | generate a sequence for this audio file on the show (-s) with no window: --name <file>.xsq is published in the show folder, never replacing one, and --out <folder> gets the diagnostics; then exit |
| `--composer-phrases-extract` | internal tool: read the finished shows listed in --shows (a JSON list of id, sequence and audio) on their show (-s, a copy with all controllers inactive) into the phrase library --out, and exit |
| `--composer-recipe-extract` | internal tool: read the recipes of a finished --sequence on its show (-s, a copy with all controllers inactive) into --out <recipes.json>, with --package and --authorship, and exit |
| `--composer-stage-measure` | internal tool: what the rendered --fseq of the show (-s, controllers inactive) did with the installation, with an optional --stage-score, into --out, and exit |
| `--composer-compare` | internal tool: the --generated sequence against the --corrected one of the show (-s, controllers inactive), with an optional --color-score, into --out, and exit |
| `--composer-color-measure` | internal tool: the colours the rendered --fseq of the show (-s, controllers inactive) put on the installation, with an optional --stage-score and --color-score, into --out, and exit |
| `--composer-understand` | internal tool: what the recording --audio says (with --stems role=path;...) into the folder --out, and exit |
| `--composer-figures` | internal tool: the figures of a show (-s, a copy with all controllers inactive), their geometry and parts, into the folder --out, and exit |
| `--composer-production` | internal tool: checks the --sequence of the show (-s, controllers inactive) before it goes out, into --out; with --production-package <folder> also prepares the production folder; and exit |
| `--composer-group-fidelity` | internal tool: real group effects of a generated show (--report, its report folder) rendered on its layout (-s, controllers inactive) whole, split and masked, compared light by light into --out, and exit |
| `--composer-final-render` | internal tool: renders the --sequence of the show (-s, controllers inactive) with the native renderer where xLights plays it from, checks it frame by frame against the sequence (an earlier render is kept aside), writes the check into --out, and exit |
| `--composer-reference-study` | internal tool: measure a finished --sequence on its show (-s, a copy with all controllers inactive), render it and draw the whole display at chosen --times (or its own changes), to --out, and exit |
| `--composer-assist` <v> | internal tool used by the Show Composer window: lrclib, transcribe or describe the song --audio, brief (colour ideas from the text of --lyrics, through Groq), artistic-check (whether that reading comes from Groq now, from its cache or from this computer), or transcript-lrc (lyrics from --transcript), answer to --out, and exit; nothing is sent without --allow-upload |
| `--composer-reference-profile` | internal tool: write a style profile measured from --studies (study folders separated by ';') to --out, named --study-id, and exit |
| `--composer-snapshots` | internal tool: write PNG pictures of --models at --times in a rendered --fseq of the show (-s) with all controllers inactive, to --out, and exit |

## Baterías de pruebas (19)

| Opción | Qué hace |
|---|---|
| `--composer-writer-test` | internal test: write a synthetic sequence to a copy of a show (-s) with all controllers inactive, as --out, verify it and exit |
| `--composer-analyzer-test` | internal test: run the analyzer cases on synthetic audio written under --out, and exit |
| `--composer-lyrics-test` | internal test: run the lyrics, phonetics and alignment cases under --out, and exit |
| `--composer-visual-test` | internal test: the visual analysis, framing and storyboard on pictures and videos it draws under --out (with --vision-model <folder>, also the image-text model), and exit |
| `--composer-learning-test` | internal test: the review of a show's pictures and videos, its approval, the labels of the library, the model measured against them and the preferences learned, under --out, and exit |
| `--composer-media-test` | internal test: the media library on pictures, an animation and a video it makes under --out, and exit |
| `--composer-assist-test` | internal test: LRCLIB, Groq and Gemini against stand-ins (nothing is sent), under --out, and exit |
| `--composer-faces-test` | internal test: write, render and check a singing face on a copy of a show (-s) with all controllers inactive, as --out, and exit |
| `--composer-plan-test` | internal test: run the composition planner cases under --out, also on the show (-s) if given, and exit |
| `--composer-choreography-test` | internal test: choreograph synthetic plans under --out, also on the show (-s) if given, and exit |
| `--composer-hand-test` | internal test: hearing a song made up here and building a show on it (nothing is written), and exit |
| `--composer-phrases-test` | internal test: reading shows into phrases and playing them on another song (nothing is written), and exit |
| `--composer-color-test` | internal test: the colour space, harmonies, palettes, the colour director, gesture colours and the artistic analysis with a simulated service, under --out, and exit |
| `--composer-stage-test` | internal test: light fields, the stage space, the Stage Field effect rendered across figures, layers and the global director, under --out, and exit |
| `--composer-understanding-test` | internal test: what the recording says, the voices, the figures and who performs what, under --out, and exit |
| `--composer-recipe-test` | internal test: recipes, the artistic director and the colour engine under --out, and exit |
| `--composer-pipeline-test` | internal test: run the generation pipeline cases under --out, also every level on the show (-s) with --audio, and exit |
| `--composer-ui-test` | internal test: drive Show Composer through its window on the show (-s) with all controllers inactive, with --audio and --lyrics, writing results and screenshots to --out, and exit |
| `--composer-validator-test` | internal test: run the validator cases on a synthetic show written under --out, and exit |

## Opciones de las acciones (95)

| Opción | Qué hace |
|---|---|
| `--out` <v> | file name of the sequence written by --composer-writer-test, or folder for --composer-validator-test |
| `--fseq` <v> | rendered file checked by --composer-validate |
| `--xtiming` <v> | with --composer-analyze-song: also write the timing tracks to this .xtiming file |
| `--report` <v> | with --composer-analyze-song: also write the summary to this file |
| `--analysis-interval` <v> | with --composer-analyze-song: milliseconds between energy points (default 100) |
| `--onset-sensitivity` <v> | with --composer-analyze-song: higher finds fewer onsets (default 1.5) |
| `--cancel-file` <v> | with --composer-analyze-song and --composer-generate: stop without publishing anything if this file appears |
| `--reference` <v> | with --composer-analyze-song: score against this reviewed reference file |
| `--decisions` <v> | with --composer-review: the decisions file |
| `--report` <v> | with --composer-review: the report folder of the generation |
| `--labels` <v> | with --composer-media-eval: a validation set with labels |
| `--sample` <v> | with --composer-media-eval: how many files the validation set has (24) |
| `--vision-model` <v> | with --composer-visual-test or --composer-generate: the folder holding the image-text model (siglip-base-patch16-224) |
| `--plan` <v> | with --composer-choreography-test: a composition-plan.json to choreograph against the show (-s) |
| `--profile` <v> | with --composer-choreography-test and --composer-generate: a style profile JSON |
| `--level` <v> | with --composer-choreography-test, --composer-generate and --composer-pipeline-test: conservative, balanced or creative |
| `--seed` <v> | with --composer-choreography-test and --composer-generate: the seed, instead of the plan's |
| `--templates` <v> | with --composer-choreography-test and --composer-generate: a template folder instead of resources/composer/templates |
| `--name` <v> | with --composer-generate: the sequence's file name, ending in .xsq |
| `--lyrics` <v> | with --composer-generate and --composer-pipeline-test: lyrics as plain text, LRC or SRT (UTF-8) |
| `--timing` <v> | with --composer-generate and --composer-pipeline-test: an .xtiming with a synchronized lyrics track, which wins over any other time |
| `--timing-track` <v> | with --composer-generate: which track of --timing holds the lyrics |
| `--lyric-session` <v> | with --composer-generate: the marks saved by Sync Lyrics |
| `--corrections` <v> | with --composer-generate: a corrections file to apply |
| `--previous` <v> | with --composer-generate: the .composer.json of an earlier generation, whose corrections and locks are kept |
| `--roles` <v> | with --composer-generate: a roles.json instead of <show>/ShowComposer/roles.json |
| `--cache` <v> | with --composer-generate: the analysis cache folder instead of <show>/ShowComposer/cache |
| `--themes` <v> | with --composer-generate: a theme catalogue JSON instead of resources/composer/themes.json |
| `--character` <v> | with --composer-generate: a song description saved by the music assistant |
| `--transcript` <v> | with --composer-generate: a transcription saved by the music assistant, matched to the lyrics for word times |
| `--media-folders` <v> | with --composer-generate: picture and video folders, separated by ';' |
| `--scan-media` | with --composer-generate: search the media folders again before choosing |
| `--media-manual-only` | with --composer-generate: only the pictures and videos a person assigned |
| `--media-share` <v> | with --composer-generate: at most this share of the song (0-1) with a picture or a video |
| `--copy-media` | with --composer-generate: the person agreed to copy media outside the show into its Images and Videos folders |
| `--analyze-media` | with --composer-generate: look at the pictures and videos again before planning (with --vision-model, also with the image-text model) |
| `--media-variant` <v> | with --composer-generate: another visual montage from the same files (a number) |
| `--no-learning` | with --composer-generate: ignore the show maker's preferences (ShowComposer/preferences.json) |
| `--recipes` <v> | with --composer-generate: a recipes.json instead of <show>/ShowComposer/recipes.json |
| `--phrases` <v> | with --composer-generate: a phrases.json written by --composer-phrases-extract on this same layout; the house plays phrases of those finished shows on the song's beats, under its faces, words and pictures |
| `--show-mood` <v> | with --composer-generate --phrases: auto (the song decides), calm, lively or harmonic |
| `--phrase-shows` <v> | with --composer-generate --phrases: ids separated by ',' to use only those shows; -<id> leaves one out |
| `--hand` <v> | with --composer-generate: a phrases.json of this same layout read as gestures; the house is built with them on this song's own bars, drums and voices, under its faces, words and pictures |
| `--pace` <v> | with --composer-generate --hand: auto (how the song feels), calm, medium or lively |
| `--ear` <v> | with --composer-generate: the folder with beat_this.onnx, mel-filterbank.bin and htdemucs.onnx, to hear beats, bars, drums and the choir on this computer; auto: <show>/ai-models (what --hand uses) |
| `--lead-faces` <v> | with --composer-generate --ear: the faces of the lead voice, separated by ';' |
| `--choir-faces` <v> | with --composer-generate --ear: the faces of the choir, separated by ';'; as many sing as voices are heard |
| `--shows` <v> | with --composer-phrases-extract: the list of finished shows |
| `--no-recipes` | with --composer-generate: no recipes, only the templates |
| `--color-director` <v> | with --composer-generate: on or off, whether the colours are directed by scene and figure (default: on, or the previous show's) |
| `--color-style` <v> | with --composer-generate: 0 contained (one hue and its lights) to 1 expressive (more hues when the music earns them) |
| `--color-variety` <v> | with --composer-generate: 0-1, how many colour roles share a scene |
| `--color-contrast` <v> | with --composer-generate: 0-1, how much contrast between colours |
| `--color-accents` <v> | with --composer-generate: 0-1, how strong the accents are |
| `--color-evolution` <v> | with --composer-generate: 0-1, how far the palette moves from scene to scene |
| `--song-colors` <v> | with --composer-generate: the song's colours, #RRGGBB separated by commas (none: clear them) |
| `--stage-director` <v> | with --composer-generate: on or off, whether the whole installation is directed as one stage (default: on, or the previous show's) |
| `--art-direction` <v> | with --composer-generate: f19, direction, motifs, full, compositions, presence, orchestra or calibrated, how far the stage director develops the song's visual ideas and commands the house (default: calibrated, or the previous show's) |
| `--ambient-level` <v> | with --composer-generate: 0.05-1, how bright the figures a scene keeps as a quiet glow are (default: 0.4, or the previous show's) |
| `--composition-plan` <v> | with --composer-generate: song (the compositions planned for the whole song) or local (scene by scene); default: as the level says |
| `--keep-outside` <v> | with --composer-generate: an earlier sequence of the same song; only --only-scene is made again, everything else kept as it was |
| `--group-presence` <v> | with --composer-generate: mask (group effects kept whole, each member's presence on its own row) or split (one effect per figure); default: as the level says |
| `--understanding` <v> | with --composer-generate: on or off, whether the voices and figures heard in the recording are used (default: on when the song was understood) |
| `--no-color-engine` | with --composer-generate: the theme's colours, not the ones made from the song |
| `--christmas` <v> | with --composer-generate: 0-100, how far the song's colours go towards the Christmas ones (50) |
| `--variety` <v> | with --composer-generate: 0-100, how much the recipes change from scene to scene (50) |
| `--brief` <v> | with --composer-generate: a song visual brief saved by the music assistant |
| `--package` <v> | with --composer-recipe-extract: the show's name, for provenance |
| `--authorship` <v> | with --composer-recipe-extract: who made the source |
| `--stage-score` <v> | with --composer-stage-measure: a stage-score.json, to measure scenes and gestures; with --composer-compare: the generated show's score, to read who plays in each scene |
| `--generated` <v> | with --composer-compare: the sequence the composer made |
| `--corrected` <v> | with --composer-compare: the same sequence after a person corrected it in xLights |
| `--color-score` <v> | with --composer-color-measure: a color-score.json, so scenes in one colour on purpose are not counted as monotony |
| `--stems` <v> | with --composer-understand: the song's separate recordings, role=path separated by ';' (voice, chorus, narration, music) |
| `--again` | with --composer-understand: hear the audio again even if the show keeps a current reading |
| `--screens-for` <v> | with --composer-generate: installation (only screens wired to a controller get pictures automatically, the default) or preview |
| `--lyrics-mode` <v> | with --composer-generate: how words and pictures share the screens: lyrics-first, smart or free |
| `--screens` <v> | with --composer-generate: screen roles, "Name=role;Name=role" (main, secondary, tree, lyrics, narration, media, support, off) |
| `--stop-after` <v> | with --composer-generate: inputs, layout, analysis, lyrics, plan, choreography, spec, write or publish |
| `--no-render` | with --composer-generate: publish without the headless render check |
| `--production-package` <v> | with --composer-production: where to prepare the production folder (never over an existing one) |
| `--controlled` | with --composer-group-fidelity: instead of a show, real groups of the layout under a controlled presence (no --report) |
| `--audio` <v> | with --composer-pipeline-test and --composer-ui-test: a song for the runs on the show (-s) |
| `--sequence` <v> | with --composer-reference-study: the .xsq inside the show copy |
| `--acoustic` <v> | with --composer-assist brief or artistic-check: a text file with the song's acoustic summary measured on this computer (never the audio) |
| `--brief-model` <v> | with --composer-assist brief or artistic-check: a Groq chat model to prefer, if the key offers it |
| `--refresh` | with --composer-assist artistic-check: ask Groq even when an answer is kept (needs --allow-upload) |
| `--allow-upload` | with --composer-assist: the person agreed in the window to send this song to the service |
| `--language` <v> | with --composer-assist transcribe: the language sung (es by default, en, ...; auto: the service tells) |
| `--query` <v> | with --composer-assist lrclib: "Artist - Title" |
| `--duration` <v> | with --composer-assist lrclib: the song's length in seconds |
| `--studies` <v> | with --composer-reference-profile: study folders written by --composer-reference-study, separated by ';' |
| `--study-id` <v> | with --composer-reference-study: a short name for the reports |
| `--models` <v> | with --composer-snapshots: model names separated by ';' |
| `--times` <v> | with --composer-snapshots: times in milliseconds separated by ',' |
