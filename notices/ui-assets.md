# T3DS interface artwork

The 3DS build and offline demo use the same [binary atlas](../assets/ui.bin). It includes these works.

- [Tabler Icons](https://github.com/tabler/tabler-icons), copyright 2020–2026 Paweł Kuna, [MIT](tabler.txt). T3DS rasterizes selected icons from `@tabler/icons-react-native` 3.44.0, the package used by T3 Code for Android, as 16 and 20 pixel alpha masks.
- [Google Noto Emoji](https://github.com/googlefonts/noto-emoji), copyright Google and the Noto Emoji contributors, [Apache License 2.0](Apache-2.0.txt). T3DS extracts the Google artwork from the clean 16 pixel PNG sheet, quantizes its color and alpha channels to four bits each, and draws it at the text size.
- [emoji-data](https://github.com/iamcal/emoji-data/tree/e77759c296ed37beb0dbd63908b43d8619509c6d), copyright 2013 Cal Henderson, [MIT](emoji-data.txt). T3DS indexes Unicode sequences and short names, omits presentation selectors in lookup keys and adds aliases for T3 reactions. The artwork comes from the Google sheet only.

## Regenerating the atlas

Regular builds use the checked-in assets. To change the icons, install Pillow and `resvg-py==0.5.0`, unpack `@tabler/icons-react-native@3.44.0` and place [emoji.json](https://raw.githubusercontent.com/iamcal/emoji-data/e77759c296ed37beb0dbd63908b43d8619509c6d/emoji.json) and [sheet_google_16_clean.png](https://raw.githubusercontent.com/iamcal/emoji-data/e77759c296ed37beb0dbd63908b43d8619509c6d/sheets-clean/sheet_google_16_clean.png) together in a directory. From the repository root, run

```sh
python3 assets/generate.py /path/to/tabler/package /path/to/emoji-inputs
```

The [generator](../assets/generate.py) checks the source version and both emoji input checksums. Commit `assets/ui.bin` and `assets/icons.inc` together.
