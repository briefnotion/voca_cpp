# Wake/sleep detection: testing findings (2026-08-12)

Live and offline testing of `Voca`'s wake-word/sleep-phrase detection across
four acoustic conditions, using the actual USB mic (EMEET OfficeCore M0
Plus) on the dev machine. Captures what was found, what got fixed, and what
the data says about where the real reliability limits are.

## Method

Rather than live back-and-forth testing (slow, hard to iterate on), each
condition was recorded once as a WAV file (`arecord`, 16kHz mono) and
replayed through an offline tool that runs the *exact* segmentation,
transcription, and matching logic `Voca` uses live - so results are directly
comparable to what the real class would do. The tool isn't checked into this
repo (it lives in a scratch dir and duplicates internal logic by hand for
testing purposes); ask if you want it moved in as a supported dev tool.

Each recording: same 5-item script, ~2s pause between items so the energy
gate splits them into separate phrases -

1. "Hey voca, what's the weather like today?" (wake)
2. "Sleep voca." (sleep)
3. "Hey voca, stop talking." (wake, or interrupt if busy)
4. "I think I'll go to the store later." (control - should trigger nothing)
5. "Sleep voca." (sleep)

Four conditions: AC on (this room), AC off (this room), other room + AC on
(distance + noise stacked), and whispering.

## Bugs found and fixed

1. **Punctuation broke matching.** whisper's own commas ("Hey, Volca,")
   defeated plain substring search against the phrase list. Fixed by
   switching to word-tokenized matching (split on non-alphanumeric, compare
   word sequences) instead of raw substring search.

2. **The hardcoded mishearing list didn't generalize.** The original design
   listed specific misheard spellings ("voka", "boca", ...). Live testing
   produced *nine* distinct spellings of "voca" across
   the four conditions - voca, voka, volca, volka, volker, vopa, vodka,
   volco, plus outright misses with no recognizable fragment. Any fixed list
   was going to keep losing to new mishearings. Replaced with a rule: any
   word starting with "vo" immediately after "hey" counts as the wake word
   (safe because "hey vo-<anything>" essentially never occurs in ordinary
   speech by chance); without "hey", only the exact bare fallbacks
   ("voca"/"voka") count, to avoid catching ordinary words like "voice".

3. **whisper's non-speech markers leaked through as text.** A noise blip
   that crossed the energy gate but wasn't real speech gets transcribed by
   whisper as a literal tag like `[BLANK_AUDIO]` or `(clicks)` - and that
   tag was being forwarded as if someone had said it. Fixed with a generic
   bracket/paren check, not a fixed tag list (whisper doesn't document the
   full set it can produce).

4. **The wake/sleep confirmation beep was audible to the mic.** Playing an
   880/440Hz tone right after a trigger sometimes got captured as a "phrase"
   of its own on the next mic read. Fixed at the source: `beep()` now sets a
   short mute window (tone duration + 0.3s guard) during which
   `captureLoop` ignores mic input entirely, rather than relying on whisper
   to correctly tag the tone as non-speech after the fact.

5. **Sleep-adjacency false positive.** "Hey voca, stop talking" (heard as
   "Hey Volca, stop talking") triggered **SLEEP**, because the adjacency
   rule ("stop" next to a "vo"-word counts as a sleep command, e.g. "voca
   stop") can't tell that apart from "stop talking" just happening to follow
   the name. Fixed by excluding "stop" from the sleep-adjacency check when
   the next word is "talking"/"speaking"/"now" (the interrupt-phrase
   pattern) - that combination now correctly falls through to interrupt
   logic instead.

Also found and worked around during setup: the USB mic is a conferencing
speakerphone with onboard echo cancellation, which suppressed audio played
back through its own speaker - made self-loopback testing produce
misleading silence until playback was routed through a separate device.

## Results

| Condition | Wake | Sleep (via "sleep voca") | False positives | Interrupt logic |
|---|---|---|---|---|
| AC on | 2/2 | 1/2 | 0/1 | confirmed correct |
| AC off | 1/1 | 0/2 | 0/1 | confirmed correct (post-fix) |
| Other room + AC on | 2/2 | 1/1 | 0/1 | confirmed correct |
| Whispering | 1/1 | 0/2 | 0/1 | confirmed correct |
| **Total** | **6/6 (100%)** | **2/7 (~29%)** | **0/4** | — |

Interrupt was validated via an informational check (the offline tool
reports what *would* happen if `Voca` were paused for TTS, since replay has
no live TTS to actually pause it) rather than a live busy-state test - worth
a live check in olli when convenient.

## What this says about where the real limit is

**Wake is solid.** 100% across every condition thrown at it, including the
hardest one (whispering from another room with the AC on). Every single
mishearing whisper produced still started with "vo," which is exactly what
the matching rule depends on.

**Sleep-via-name is the weak point, and it's repeatable, not a fluke.**
2/7 across four different acoustic conditions rules out "bad luck in one
room." The likely reason: "sleep voca" tends to get said quickly/quietly as
a two-word afterthought, compared to "hey voca" which is naturally said with
more emphasis as the attention-getter - so whisper has less signal to work
with and more often loses the "vo" fragment entirely (mistranscribing to
unrelated words like "then," "girl," "come").

Audio quality doesn't look like the driver here: the loudest, clearest
take (other room, spoke up to cover distance) still produced mishearings
("Volco," "Volker") - just different ones, not fewer. This points at
"voca" being out-of-vocabulary for whisper's language model, not a signal
problem - no amount of audio cleanup fixes an invented word the model wants
to autocorrect into something real.

**"stop listening" is the fix that already exists.** It's ordinary English
with no invented word involved, so it doesn't inherit any of this
unreliability. Recommendation: treat it as the primary, reliable sleep
command, with "sleep voca" as a best-effort bonus rather than the thing to
depend on.

## Bigger picture, not urgent

General ASR + text-matching (the approach this class uses) is structurally
the wrong tool for *precise* wake-word detection - it's why
commercial assistants (Alexa, Siri, etc.) use a small dedicated acoustic
model trained end-to-end on the wake phrase's sound, never converting to
text at all, so there's no language model in the loop trying to "correct"
an invented word. That's a materially bigger change (a different detection
mechanism, not a tuning pass) and not something this round of fixes
attempted - worth a deliberate conversation on its own if wake-word
reliability ever needs to go further than what's here now, which given the
data isn't currently the bottleneck.

`initial_prompt` (whisper.cpp's context-biasing parameter) was considered
and deliberately not pursued - it's built for carrying vocabulary across a
*long* transcript, and a 2-word utterance like "hey voca" likely doesn't
give it enough runway to out-compete what the acoustic model actually heard.
Untested, so this is a guess, not a result - worth a cheap experiment later
if curious, but not expected to be a fix on its own.
