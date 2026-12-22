# LZMA SDK: 7z decoder

Part of the [LZMA SDK](https://www.7-zip.org/sdk.html) by Igor Pavlov, used by `src/prepare/sevenzip.c`
to read ROMs in 7z. **Public domain**, as stated at the top of every file.

| | |
|---|---|
| Version | 26.06 |
| Taken from | https://github.com/ip7z/7zip, tag `26.06` (commit `d3296e39e1f1f92c7b41c0c3848e65640428d42d`), folder `C/` |
| Changes | None. Only the files needed to read 7z are here |

Built with `-DZ7_PPMD_SUPPORT -DZ7_EXTRACT_ONLY`. It reads LZMA, LZMA2, PPMd, stored files and the usual
filters. There is no support for passwords or for other methods (Deflate, BZip2, Zstandard...).

To update it, copy the same files from a newer tag, change the table above and run the 7z tests again.
