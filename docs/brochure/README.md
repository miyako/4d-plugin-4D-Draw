# Brochure

Eight A4 pages in English, Japanese, French, German and Spanish.

```bash
python3 docs/brochure/build.py
```

Add `--lang ja` for one edition, `--shots` to draw the pictures again and `--preview` for page images in `.build/preview`. Chrome or Chromium prints the PDF.

- `template.html` and `brochure.css`: the pages
- `strings/<lang>.json`: the text
- `images/product/`: screens, made by the plug-in through `tools/render_images.py`
- `images/art/`: illustrations for the cover and banners, generated with OpenRouter; `manifest.json` has each model, prompt and cost. They show no product interface, and the last page says they are generated

The translations have not been reviewed by native speakers.
