# Brochure

Eight A4 pages in English, Japanese, French, German and Spanish.

```bash
python3 docs/brochure/build.py
```

Add `--lang ja` for one edition, `--shots` to draw the pictures again and `--preview` for page images in `.build/preview`. Chrome or Chromium prints the PDF.

- `template.html` and `brochure.css`: the pages
- `strings/<lang>.json`: the text
- `images/`: drawings and screens, all made by the plug-in through `tools/render_images.py`

The translations have not been reviewed by native speakers.
