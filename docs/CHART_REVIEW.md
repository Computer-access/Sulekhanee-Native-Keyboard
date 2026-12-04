# Chart review

The reference charts are pictures; they were read by eye (enlarged) on 2026-11-30.
Please check these places with a native reader and correct `input/layouts/*.tsv`
(then run `build.cmd`; nothing else needs to change).

| Script | Key | Chart shows | Typed now | Question |
|--------|-----|-------------|-----------|----------|
| Bengali, Odia | Shift+F | a sign with a stroke above a dotted circle | nothing | Which character is it? |
| Bengali (Assamese) | t x | not in the chart | ৎ (khanda ta) | Which key types ৎ? |
| Bengali | V / Shift+V | ৱ / ৰ (Assamese letters) | ৱ / ৰ | Also for Bengali, or ব? |
| Devanagari | Shift+F | candra sign above a dotted circle | ॅ | Right sign? |
| Devanagari | ` and ' | curly quotes “ ” | ASCII ` ' | Should they type curly quotes? |
| Telugu | x after a consonant | (Telugu has a nukta since Unicode 10) | nothing | Add the Telugu nukta? |
| Tamil | Q, W, D, G, K, B, P, M, C, J (Shift) | same letter on both levels | same letter | As the chart (no aspirates) |
| All chart scripts | avagraha ऽ | not in the charts | not available | Needed (Sanskrit words in Hindi/Marathi)? |

Combinations with `x` taken from the chart examples:
Devanagari ऋ→ॠ, ृ→ॄ, ऍ→ॲ; Telugu ర→ఱ, ఋ→ౠ, ృ→ౄ, చ→ౘ, జ→ౙ; Tamil ந→ன, ள→ழ;
Malayalam ര→റ, ള→ഴ, ഋ→ൠ, ൃ→ൄ; Gujarati ઋ→ૠ, ૃ→ૄ; Bengali ঋ→ৠ, ৃ→ৄ, ত→ৎ;
Odia ଋ→ୠ, ୃ→ୄ. After any other consonant, `x` adds the nukta (Devanagari,
Gurmukhi, Gujarati, Bengali, Odia).
