# Site

The product site of 4D Draw, made with Astro and Starlight.

```bash
cd site && npm ci && npm run build
```

`npm run dev` shows it while you edit. The **Site** workflow (`.github/workflows/pages.yml`) publishes it to GitHub Pages; start it by hand.

- `src/content/docs/`: the pages written for the site
- `scripts/sync-content.mjs`: copies the manual, the migration guide, the compatibility page, the tutorial's README and the brochure from the repository before each build
- `scripts/check-links.mjs`: stops the build on a broken link or a missing picture
- `public/gallery/`: pictures drawn by `python3 tools/render_images.py`
- `src/assets/art/`: illustrations generated with OpenRouter, listed in `docs/brochure/images/art/manifest.json`; the cards also use some of the brochure's
