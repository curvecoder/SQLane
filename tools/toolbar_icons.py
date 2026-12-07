"""Generates the 32-bit toolbar bitmaps of SQLTools from the Fluent UI System Icons font.

The font (MIT, https://github.com/microsoft/fluentui-system-icons) is not stored in the repository:
download fonts/FluentSystemIcons-Regular.ttf, FluentSystemIcons-Regular.json,
FluentSystemIcons-Filled.ttf and FluentSystemIcons-Filled.json from that repository, then run

    python tools/toolbar_icons.py <folder holding the four files> [A|B|mono]

Without a style, the three are written. They are all part of the application: the user picks one in
Tools > Settings (App/IconStyle.h), and each has its own bitmaps in SQLTools/res, listed by
FILE_SUFFIXES below.

Each glyph is drawn in two tones, as in Visual Studio 2022: the Filled style underneath in the
colour of the function family, the Regular outline on top. Style B (default) fills with a pale tint
of the family colour and outlines in a dark shade of it; style A fills with the family colour and
outlines in grey; style mono draws the outline alone, as the strips did before the two-tone
rendering. Icons of the neutral family are always a grey outline without fill.

Each strip keeps the button order of its TOOLBAR resource in SQLTools/SQLTools.rc: the bitmaps are
indexed by position, so a new button needs a new entry here at the same place.
"""

import json
import re
import sys
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

GREY = (66, 66, 66)
BLUE = (0, 103, 192)  # FlatVisualStyle kAccent
GREEN = (16, 124, 16)
RED = (196, 43, 28)
EXCEL_GREEN = (33, 115, 70)
AMBER = (222, 148, 0)
TEAL = (0, 133, 133)
VIOLET = (125, 82, 190)
NEUTRAL = (150, 150, 150)

Colour = tuple[int, int, int]

# Style to the part of the file name it adds: style B is the application's default and keeps the plain
# name of the strip (FileToolbar.bmp, FileToolbar24.bmp), A gives FileToolbarStrong.bmp, mono
# FileToolbarMono.bmp. SQLTools.rc names these files.
FILE_SUFFIXES = {"B": "", "A": "Strong", "mono": "Mono"}
DEFAULT_STYLE = "B"
FILL_TINT = 0.55  # share of white mixed into the family colour for the pale fill of style B
OUTLINE_SHADE = 0.6  # share of the family colour kept for the dark outline of style B

RES_DIR = Path(__file__).resolve().parent.parent / "SQLTools" / "res"


@dataclass(frozen=True)
class Icon:
    command: str
    glyph: str | None
    colour: Colour = NEUTRAL
    badge: str | None = None
    badge_colour: Colour = BLUE
    # Outline colour of the "mono" style, which reproduces the single-colour strips drawn before the
    # two-tone rendering existed.
    mono_colour: Colour = GREY
    # A fill would blur the inner strokes of the globe and of the spreadsheet grid.
    outline_only: bool = False


FILE_TOOLBAR = [
    Icon("ID_FILE_NEW", "document_add", BLUE),
    Icon("ID_FILE_OPEN", "folder_open", AMBER),
    Icon("ID_FILE_SAVE", "save", BLUE),
    Icon("ID_FILE_SAVE_ALL", "save_multiple", BLUE),
    Icon("ID_WORKSPACE_OPEN", "folder_briefcase", AMBER),
    Icon("ID_WORKSPACE_SAVE", "document_briefcase", AMBER),
    Icon("ID_WORKSPACE_OPEN_AUTOSAVED", "history", AMBER),
    Icon("ID_WORKSPACE_SAVE_QUICK", "camera", AMBER),
    Icon("ID_VIEW_FILE_PANEL", "panel_left"),
    Icon("ID_FILE_SYNC_LOCATION", "folder_sync", AMBER),
    Icon("ID_EDIT_CUT", "cut"),
    Icon("ID_EDIT_COPY", "copy"),
    Icon("ID_EDIT_PASTE", "clipboard_paste"),
    Icon("ID_EDIT_UNDO", "arrow_undo"),
    Icon("ID_EDIT_REDO", "arrow_redo"),
    Icon("ID_EDIT_FIND", "search", BLUE),
    Icon("ID_EDIT_REPLACE", "search", BLUE, badge="arrow_swap"),
    Icon("ID_EDIT_FIND_NEXT", "search", BLUE, badge="arrow_down"),
    Icon("ID_EDIT_FIND_PREVIOUS", "search", BLUE, badge="arrow_up"),
    Icon("ID_FILE_FIND_IN_FILE", "folder_search", AMBER),
    Icon("ID_EDIT_COMMENT", "comment_add"),
    Icon("ID_EDIT_UNCOMMENT", "comment_off"),
    Icon("ID_EDIT_LOWER", "text_case_lowercase"),
    Icon("ID_EDIT_UPPER", "text_case_uppercase"),
    Icon("ID_EDIT_FIND_MATCH", "braces"),
    Icon("ID_EDIT_EXPAND_TEMPLATE", "text_expand"),
    Icon("ID_EDIT_BKM_TOGGLE", "bookmark", BLUE, mono_colour=BLUE),
    Icon("ID_EDIT_BKM_NEXT", "bookmark", BLUE, badge="arrow_down", badge_colour=GREY, mono_colour=BLUE),
    Icon("ID_EDIT_BKM_PREV", "bookmark", BLUE, badge="arrow_up", badge_colour=GREY, mono_colour=BLUE),
    Icon("ID_EDIT_BKM_REMOVE_ALL", "bookmark", BLUE, badge="dismiss", badge_colour=RED, mono_colour=BLUE),
]

SQL_TOOLBAR = [
    Icon("ID_SQL_CANCEL", "stop", RED, mono_colour=RED),
    Icon("ID_SQL_COMMIT", "database", TEAL, badge="checkmark", badge_colour=GREEN),
    Icon("ID_SQL_ROLLBACK", "database", TEAL, badge="arrow_undo", badge_colour=RED),
    Icon("ID_SQL_EXECUTE_CURRENT", "play", GREEN, mono_colour=GREEN),
    Icon("ID_SQL_EXECUTE_CURRENT_AND_STEP", "play", GREEN, badge="arrow_down", badge_colour=GREY, mono_colour=GREEN),
    Icon("ID_SQL_EXECUTE", "play_multiple", GREEN, mono_colour=GREEN),
    Icon("ID_SQL_EXECUTE_IN_SQLPLUS", "window_console"),
    Icon("ID_SQL_NEXT_ERROR", "error_circle", RED, badge="arrow_down", badge_colour=GREY, mono_colour=RED),
    Icon("ID_SQL_PREV_ERROR", "error_circle", RED, badge="arrow_up", badge_colour=GREY, mono_colour=RED),
    Icon("ID_SQL_DB_SOURCE", "document_database", TEAL),
    Icon("ID_SQL_EXPLAIN_PLAN", "text_bullet_list_tree", VIOLET),
    Icon("ID_SQL_DESCRIBE", "database_search", TEAL),
    Icon("ID_SQL_DBMS_OUTPUT", "text_description"),
    Icon("ID_SQL_SESSION_STATISTICS", "data_histogram", VIOLET),
    Icon("ID_SQL_SUBSTITUTION_VARIABLES", "braces_variable"),
]

CONNECT_TOOLBAR = [
    Icon("ID_SQL_CONNECT", "plug_connected", TEAL),
    Icon("ID_SQL_DISCONNECT", "plug_disconnected", TEAL),
    Icon("ID_SQL_RECONNECT", "plug_connected", TEAL, badge="arrow_sync"),
    # The connection combo box replaces this button: its image is never drawn.
    Icon("ID_SQL_CONN_DESCRIPTION", None),
    Icon("ID_SQL_READ_ONLY", "lock_closed"),
]

BOOKLET_TOOLBAR = [
    Icon("ID_BOOKLET_RESULT", "table", TEAL),
    Icon("ID_BOOKLET_STATISTICS", "data_histogram", VIOLET),
    Icon("ID_BOOKLET_SQL_PLAN", "text_bullet_list_tree", VIOLET),
    Icon("ID_BOOKLET_OUTPUT", "text_description"),
    Icon("ID_BOOKLET_HISTORY", "history"),
    Icon("ID_BOOKLET_BINDS", "number_symbol"),
    Icon("ID_GRID_ROTATE", "table_switch"),
    Icon("ID_GRID_DATA_FIT", "auto_fit_width"),
    Icon("ID_GRID_HEADER_FIT", "table_resize_column"),
    Icon("ID_GRID_MOVE_HOME", "previous"),
    Icon("ID_GRID_MOVE_PGUP", "rewind"),
    Icon("ID_GRID_MOVE_UP", "caret_left"),
    Icon("ID_GRID_MOVE_DOWN", "caret_right"),
    Icon("ID_GRID_MOVE_PGDOWN", "fast_forward"),
    Icon("ID_GRID_MOVE_END", "next"),
    Icon("ID_GRID_EXPORT", "arrow_export_ltr"),
    Icon("ID_GRID_SETTINGS", "settings"),
    Icon("ID_BOOKLET_PIN", "pin"),
    Icon("ID_BOOKLET_UNPIN", "pin_off"),
    Icon("ID_GRID_OPEN_WITH_IE", "globe", BLUE, mono_colour=BLUE, outline_only=True),
    Icon("ID_GRID_OPEN_WITH_EXCEL", "document_table", EXCEL_GREEN, mono_colour=EXCEL_GREEN, outline_only=True),
    Icon("ID_GRID_CLEAR_RECORDS", "eraser"),
]

GRID_POPUP_TOOLBAR = [
    Icon("ID_GRIDPOPUP_TEXT", "text_t"),
    Icon("ID_GRIDPOPUP_HTML", "code"),
    Icon("ID_GRIDPOPUP_WORDWRAP", "text_wrap"),
]

# Every strip gets a 24 px set: the toolbars load it from 150 % (CMFCToolBar also shows it with
# the large icons option below 150 %).
STRIPS = [
    ("FileToolbar", FILE_TOOLBAR, (16, 24)),
    ("SqlToolbar", SQL_TOOLBAR, (16, 24)),
    ("ConnectToolbar", CONNECT_TOOLBAR, (16, 24)),
    ("BookletToolbar", BOOKLET_TOOLBAR, (16, 24)),
    ("GridPopupToolbar", GRID_POPUP_TOOLBAR, (16, 24)),
]

# A badge covers the lower right part of the glyph, drawn from the design size just below it.
BADGE_SIZE = {16: 10, 24: 14}
BADGE_DESIGN = {16: 12, 24: 16}


class GlyphFont:
    """One Fluent style (Regular or Filled): glyph name and design size to code point and rendering."""

    def __init__(self, folder: Path, style: str):
        self._font_path = str(folder / f"FluentSystemIcons-{style}.ttf")
        codes = json.loads((folder / f"FluentSystemIcons-{style}.json").read_text(encoding="utf-8"))
        suffix = style.lower()
        self._codes: dict[tuple[str, int], int] = {}
        for key, code in codes.items():
            match = re.fullmatch(rf"ic_fluent_(.+)_(\d+)_{suffix}", key)
            if match:
                self._codes[(match.group(1), int(match.group(2)))] = code
        self._fonts: dict[int, ImageFont.FreeTypeFont] = {}

    def has(self, name: str) -> bool:
        return any(glyph == name for (glyph, _) in self._codes)

    def _code(self, name: str, design: int) -> int:
        """The glyph drawn for this design size, else the nearest size Fluent provides."""
        sizes = sorted(size for (glyph, size) in self._codes if glyph == name)
        if not sizes:
            raise KeyError(f"no Fluent glyph named {name}")
        nearest = min(sizes, key=lambda size: (abs(size - design), -size))
        return self._codes[(name, nearest)]

    def mask(self, name: str, design: int, pixels: int) -> Image.Image:
        """Coverage of the glyph in a pixels x pixels square: Fluent glyphs fill the whole em box."""
        font = self._fonts.get(pixels)
        if font is None:
            font = ImageFont.truetype(self._font_path, pixels)
            self._fonts[pixels] = font
        mask = Image.new("L", (pixels, pixels), 0)
        ImageDraw.Draw(mask).text((0, pixels), chr(self._code(name, design)), fill=255, font=font, anchor="ls")
        return mask


@dataclass(frozen=True)
class GlyphFonts:
    outline: GlyphFont
    filled: GlyphFont

    @classmethod
    def load(cls, folder: Path) -> "GlyphFonts":
        return cls(GlyphFont(folder, "Regular"), GlyphFont(folder, "Filled"))


def mix_with_white(colour: Colour) -> Colour:
    return tuple(round(channel + (255 - channel) * FILL_TINT) for channel in colour)


def shade(colour: Colour) -> Colour:
    return tuple(round(channel * OUTLINE_SHADE) for channel in colour)


def two_tone(fill_of: Callable[[Colour], Colour], outline_of: Callable[[Colour], Colour]):
    """Neutral and outline-only icons keep their outline alone: only the coloured families get a fill."""

    def tones(icon: Icon) -> tuple[Colour | None, Colour]:
        if icon.colour == NEUTRAL or icon.outline_only:
            return None, icon.mono_colour
        return fill_of(icon.colour), outline_of(icon.colour)

    return tones


def identity(colour: Colour) -> Colour:
    return colour


def grey(_colour: Colour) -> Colour:
    return GREY


# Style name to the (fill colour or None, outline colour) of an icon.
TONE_STYLES: dict[str, Callable[[Icon], tuple[Colour | None, Colour]]] = {
    "A": two_tone(identity, grey),
    "B": two_tone(mix_with_white, shade),
    "mono": lambda icon: (None, icon.mono_colour),
}


def solid(colour: Colour, alpha: Image.Image) -> Image.Image:
    image = Image.new("RGBA", alpha.size, colour + (0,))
    image.putalpha(alpha)
    return image


def render_glyph(fonts: GlyphFonts, icon: Icon, size: int, style: str) -> Image.Image:
    fill, outline = TONE_STYLES[style](icon)
    outline_image = solid(outline, fonts.outline.mask(icon.glyph, size, size))
    # Not every glyph exists in Filled: it then keeps its single outline, without fill.
    if fill is None or not fonts.filled.has(icon.glyph):
        return outline_image
    fill_image = solid(fill, fonts.filled.mask(icon.glyph, size, size))
    return Image.alpha_composite(fill_image, outline_image)


def render(fonts: GlyphFonts, icon: Icon, size: int, style: str = DEFAULT_STYLE) -> Image.Image:
    if icon.glyph is None:
        return Image.new("RGBA", (size, size), (0, 0, 0, 0))

    image = render_glyph(fonts, icon, size, style)
    if icon.badge is None:
        return image

    badge_size = BADGE_SIZE[size]
    offset = size - badge_size
    badge = Image.new("L", (size, size), 0)
    badge.paste(fonts.outline.mask(icon.badge, BADGE_DESIGN[size], badge_size), (offset, offset))

    # A one pixel gap around the badge keeps it readable over the strokes of the main glyph.
    gap = badge.filter(ImageFilter.MaxFilter(3))
    image.putalpha(ImageChops.subtract(image.getchannel("A"), gap))
    return Image.alpha_composite(image, solid(icon.badge_colour, badge))


def render_strip(fonts: GlyphFonts, icons: list[Icon], size: int, style: str = DEFAULT_STYLE) -> Image.Image:
    strip = Image.new("RGBA", (size * len(icons), size), (0, 0, 0, 0))
    for index, icon in enumerate(icons):
        strip.alpha_composite(render(fonts, icon, size, style), (index * size, 0))
    return strip


def write_strip(fonts: GlyphFonts, name: str, icons: list[Icon], size: int, style: str) -> Path:
    size_suffix = "" if size == 16 else str(size)
    path = RES_DIR / f"{name}{FILE_SUFFIXES[style]}{size_suffix}.bmp"
    # Pillow writes RGBA as a 32-bit BI_RGB bitmap with straight alpha, which CMFCToolBarImages
    # premultiplies itself and ImageList_Add accepts as is.
    render_strip(fonts, icons, size, style).save(path, format="BMP")
    return path


def main(argv: list[str]) -> int:
    if len(argv) not in (2, 3) or (len(argv) == 3 and argv[2] not in TONE_STYLES):
        print(__doc__)
        return 2
    styles = [argv[2]] if len(argv) == 3 else list(FILE_SUFFIXES)
    fonts = GlyphFonts.load(Path(argv[1]))
    for style in styles:
        for name, icons, sizes in STRIPS:
            for size in sizes:
                print(write_strip(fonts, name, icons, size, style))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
