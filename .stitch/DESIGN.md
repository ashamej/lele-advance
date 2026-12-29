# Design System: Lele Pulse — 5-Style Local Audio Studio

## 1. Visual Theme & Atmosphere
Lele Pulse（乐乐声场）is a pure offline native Qt 6 desktop local audio studio built strictly around F1–F12 core music capabilities: local library scanning, metadata & cover extraction, doubly linked list playback queue, four-mode playback, LRC lyric synchronization, playlist curation, SQLite/MySQL persistence, and Trie prefix search.

Its visual personality is **curatorial, expressive, and tactile** — Density 5 (Daily App Balanced), Variance 7 (Offset Asymmetric gallery rhythm), Motion 6 (Fluid spring ripples and crisp 60fps vinyl rotation). Instead of a single static skin, the player ships **five distinct, museum-grade art movements**, each transforming palette, stroke weight, radius, typography pairing, and canvas texture while sharing identical F-pattern and Z-pattern ergonomic layouts.

---

## 2. Five Curated Art Style Palettes

### Style A — 孟菲斯风格 (Memphis Pop Studio, Default)
- **Canvas Cream** (`#FFF9EE`) — Primary application backdrop with subtle edge geometric accents
- **Studio Paper** (`#FFFFFF`) — Elevated cards, table surface, floating dock
- **Ink Charcoal** (`#1E1B24`) — Primary text & crisp graphic borders (2px ink outline)
- **Warm Slate** (`#5C5568`) — Secondary metadata, artist/album labels
- **Pop Coral** (`#FF5D5D`) — Primary CTA, active play button, favorite heart highlight
- **Electric Teal** (`#18A89B`) — Secondary structural accent, active nav indicator
- **Sunburst Mustard** (`#F5C438`) — Geometric highlight dots, badge accents
- **Radius / Border:** 14px cards, pill buttons, crisp 2px ink border with hard offset shadow (`3px 3px 0px #1E1B24`)

### Style B — 瑞士国际风 (Swiss International Typographic)
- **Grid Alabaster** (`#F4F4F2`) — Clinical matte background with subtle baseline grid lines
- **Pure White** (`#FFFFFF`) — Strict rectangular surface panels
- **Swiss Charcoal** (`#141414`) — Primary typography & 1px structural rules
- **Neutral Graphite** (`#595959`) — Metadata, tabular indices, durations
- **Signal Vermilion** (`#D62828`) — Singular decisive accent for active state & CTA
- **Radius / Border:** 0px–2px sharp edges, zero drop shadow, 1px hairline dividers, strict tabular alignment

### Style C — 几何大胆风 (Bold Geometric / Bauhaus Poster)
- **Warm Stone** (`#F2ECE1`) — Architectural poster canvas
- **Ivory Block** (`#FBF8F3`) — Content surfaces framed in thick geometry
- **Deep Graphite** (`#1A1D23`) — Strong display text & 2px block framing
- **Muted Slate** (`#4E5663`) — Secondary track metadata
- **Cobalt Anchor** (`#1D54C8`) — Primary block accent
- **Ochre Signal** (`#E09F1F`) — Secondary rhythm bar & badge accent
- **Terracotta Red** (`#C84232`) — Active playback / heart accent
- **Radius / Border:** Mixed sharp rectangles & full circles (`999px` circular play CTA & vinyl), thick 2px borders, flat color-block hierarchy

### Style D — 侘寂风 (Wabi-Sabi Quiet Craft)
- **Raw Linen** (`#EFEAE1`) — Handmade washi paper texture canvas
- **Warm Clay Cream** (`#F7F3EC`) — Soft card fill blending into paper
- **Sumi Charcoal** (`#2D2926`) — Gentle dark ink text (never pure black)
- **Weathered Moss** (`#6F675E`) — Secondary labels & timestamps
- **Kiln Terracotta** (`#9C5E44`) — Single understated accent for active states
- **Subtle Sand Border** (`#D8CFC2`) — Soft 1px hairline divisions
- **Radius / Border:** Organic 10px–16px softened edges, zero hard shadows, generous quiet whitespace

### Style E — 水彩艺术风 (Watercolor Atelier)
- **Cold-Press Paper** (`#F8F6F2`) — Translucent wet-on-wet watercolor wash backdrop
- **Frosted Wash** (`rgba(255, 255, 255, 0.80)`) — Semi-transparent card & panel fill
- **Slate Indigo Ink** (`#24313D`) — Calm crisp typography for strong contrast
- **Mist Grey-Blue** (`#5C6D7B`) — Metadata & secondary captions
- **Cerulean Pigment** (`#2D7D9A`) — Primary accent wash
- **Blush Rose Pigment** (`#C96D76`) — Secondary accent for heart & highlights
- **Radius / Border:** Soft 18px–22px rounded surfaces, gentle translucent borders (`rgba(45, 125, 154, 0.16)`)

---

## 3. Typography Rules
- **Display / Headlines:** `Bahnschrift`, `Outfit`, `Microsoft YaHei UI` — Tight tracking (`-0.02em`), strong weight contrast (`600–700`), concise scale.
- **Body / Track Rows:** `Segoe UI`, `Microsoft YaHei UI`, `Noto Sans SC` — Relaxed leading, minimum 13px–14px, clean truncation with ellipsis.
- **Mono / Tabular Numbers:** `Cascadia Mono`, `JetBrains Mono`, `Consolas` — Track numbers (`01`, `02`), durations (`03:42`), playback clock, lyric offsets.
- **Banned:** `Inter`, generic classic serifs (`Times New Roman`, `Georgia`), screaming oversized headers.

---

## 4. Spatial Architecture: F-Pattern & Z-Pattern Layouts

### F-Pattern Workspace (Local Library & Playlists)
1. **Top Horizontal Bar (First F Stroke):** Brand smile-wave mark & page title on the left → Trie real-time search input in center → Import Folder, Add Files, 5-Style Switcher Pills, View Toggle (F-List / Grid / Z-Showcase), and DB Settings on the right.
2. **Hero Summary Band (Second F Stroke):** Left-aligned square album/style hero cover, library title, concise track count / total duration / missing badge, and horizontal primary actions (`播放全部`, `重新扫描`, `清理缺失`).
3. **Left Vertical Spine:** Local Library, protected system playlists (`我喜欢的音乐`, `最近播放`), custom playlists with accent dots & counts, and `+ 新建歌单` button.
4. **Main Scannable List / Table:** Clean left-aligned rows with `#`, Cover + Title/Artist, Album, Format, Duration, and subtle inline actions (Play, Enqueue Next, Heart, Add to Playlist, Move Up/Down for playlists, Remove).

### Z-Pattern Layouts (Playback Dock, Z-Showcase & Vinyl Lyric Stage)
1. **Floating Bottom Dock:** Bottom-left mini cover + title/artist + heart → bottom-center four-mode loop / prev / circular play-pause primary CTA / next + clickable seek bar → bottom-right mute/volume slider + queue shortcut + stage expand button.
2. **Z-Pattern Showcase View:** Top-left featured current/latest track card → top-right quick curation actions → diagonal rhythm grid of local albums/tracks → bottom action strip leading to full list.
3. **Immersive Vinyl & Sync Lyric Stage (F8):** Top-left back/collapse & active style badge → top-right 5-style ripple switcher, import `.lrc`, lyric offset `-500/+500ms`, heart, Lyrics/Queue dual toggle → diagonal center split (left 60fps rotating vinyl disc with rounded cover art, right large smooth-scrolling click-to-seek lyrics) → bottom Z-end playback bar.

---

## 5. Opening Intro Animation
- Pure dark stage (`#09090B`) reserved solely for the launch intro:
  1. `0.00–0.42`: Two crisp anti-aliased white horizon lines draw inward from the exact left and right vertical midpoints toward screen center, emitting a subtle soft bloom on collision.
  2. `0.42–0.78`: The merged center line morphs smoothly into a minimalist white single-line **smiling face line-art sketch** (arcing eyes, gentle circular contour, curving smile mouth) as `LELE PULSE · 乐乐声场` fades in below.
  3. `0.78–1.00`: The smiling mark expands faintly and dissolves as the dark curtain fades out, revealing the main player workspace smoothly.

---

## 6. Component Stylings & Anti-Patterns (Banned)
- **Buttons:** Tactile active feedback, clear primary vs. ghost hierarchy, crisp accessible contrast across all 5 art styles.
- **No Online Distractions:** Zero Discover Online tabs, zero cloud login buttons, zero online streaming badges — strictly pure local F1–F12 workflows.
- **Banned AI Tells:** No emojis anywhere in UI controls, no pure `#000000` inside the workspace (intro screen excepted), no purple/neon outer glow shadows, no overlapping text over busy artwork, no fabricated system metrics or uptime filler numbers.
