"""Generates the 32-bit toolbar bitmaps of SQLTools from the Fluent UI System Icons font.

The font (MIT, https://github.com/microsoft/fluentui-system-icons) is not stored in the repository:
download fonts/FluentSystemIcons-Regular.ttf and fonts/FluentSystemIcons-Regular.json from that
repository, then run

    python tools/toolbar_icons.py <folder holding the two files>

Each strip keeps the button order of its TOOLBAR resource in SQLTools/SQLTools.rc: the bitmaps are
indexed by position, so a new button needs a new entry here at the same place.
"""

import json
import re
import sys
from dataclasses import dataclass
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

GREY = (66, 66, 66)
BLUE = (0, 103, 192)  # FlatVisualStyle kAccent
GREEN = (16, 124, 16)
RED = (196, 43, 28)
EXCEL_GREEN = (33, 115, 70)

RES_DIR = Path(__file__).resolve().parent.parent / "SQLTools" / "res"


@dataclass(frozen=True)
class Icon:
    command: str
    glyph: str | None
    colour: tuple[int, int, int] = GREY
    badge: str | None = None
    badge_colour: tuple[int, int, int] = BLUE


FILE_TOOLBAR = [
    Icon("ID_FILE_NEW", "document_add"),
    Icon("ID_FILE_OPEN", "folder_open"),
    Icon("ID_FILE_SAVE", "save"),
    Icon("ID_FILE_SAVE_ALL", "save_multiple"),
    Icon("ID_WORKSPACE_OPEN", "folder_briefcase"),
    Icon("ID_WORKSPACE_SAVE", "document_briefcase"),
    Icon("ID_WORKSPACE_OPEN_AUTOSAVED", "history"),
    Icon("ID_WORKSPACE_SAVE_QUICK", "camera"),
    Icon("ID_VIEW_FILE_PANEL", "panel_left"),
    Icon("ID_FILE_SYNC_LOCATION", "folder_sync"),
    Icon("ID_EDIT_CUT", "cut"),
    Icon("ID_EDIT_COPY", "copy"),
    Icon("ID_EDIT_PASTE", "clipboard_paste"),
    Icon("ID_EDIT_UNDO", "arrow_undo"),
    Icon("ID_EDIT_REDO", "arrow_redo"),
    Icon("ID_EDIT_FIND", "search"),
    Icon("ID_EDIT_REPLACE", "search", badge="arrow_swap"),
    Icon("ID_EDIT_FIND_NEXT", "search", badge="arrow_down"),
    Icon("ID_EDIT_FIND_PREVIOUS", "search", badge="arrow_up"),
    Icon("ID_FILE_FIND_IN_FILE", "folder_search"),
    Icon("ID_EDIT_COMMENT", "comment_add"),
    Icon("ID_EDIT_UNCOMMENT", "comment_off"),
    Icon("ID_EDIT_LOWER", "text_case_lowercase"),
    Icon("ID_EDIT_UPPER", "text_case_uppercase"),
    Icon("ID_EDIT_FIND_MATCH", "braces"),
    Icon("ID_EDIT_EXPAND_TEMPLATE", "text_expand"),
    Icon("ID_EDIT_BKM_TOGGLE", "bookmark", BLUE),
    Icon("ID_EDIT_BKM_NEXT", "bookmark", BLUE, "arrow_down", GREY),
    Icon("ID_EDIT_BKM_PREV", "bookmark", BLUE, "arrow_up", GREY),
    Icon("ID_EDIT_BKM_REMOVE_ALL", "bookmark", BLUE, "dismiss", RED),
]

SQL_TOOLBAR = [
    Icon("ID_SQL_CANCEL", "stop", RED),
    Icon("ID_SQL_COMMIT", "database", badge="checkmark", badge_colour=GREEN),
    Icon("ID_SQL_ROLLBACK", "database", badge="arrow_undo", badge_colour=RED),
    Icon("ID_SQL_EXECUTE_CURRENT", "play", GREEN),
    Icon("ID_SQL_EXECUTE_CURRENT_AND_STEP", "play", GREEN, "arrow_down", GREY),
    Icon("ID_SQL_EXECUTE", "play_multiple", GREEN),
    Icon("ID_SQL_EXECUTE_IN_SQLPLUS", "window_console"),
    Icon("ID_SQL_NEXT_ERROR", "error_circle", RED, "arrow_down", GREY),
    Icon("ID_SQL_PREV_ERROR", "error_circle", RED, "arrow_up", GREY),
    Icon("ID_SQL_DB_SOURCE", "document_database"),
    Icon("ID_SQL_EXPLAIN_PLAN", "text_bullet_list_tree"),
    Icon("ID_SQL_DESCRIBE", "database_search"),
    Icon("ID_SQL_DBMS_OUTPUT", "text_description"),
    Icon("ID_SQL_SESSION_STATISTICS", "data_histogram"),
    Icon("ID_SQL_SUBSTITUTION_VARIABLES", "braces_variable"),
]

CONNECT_TOOLBAR = [
    Icon("ID_SQL_CONNECT", "plug_connected"),
    Icon("ID_SQL_DISCONNECT", "plug_disconnected"),
    Icon("ID_SQL_RECONNECT", "plug_connected", badge="arrow_sync"),
    # The connection combo box replaces this button: its image is never drawn.
    Icon("ID_SQL_CONN_DESCRIPTION", None),
    Icon("ID_SQL_READ_ONLY", "lock_closed"),
]

BOOKLET_TOOLBAR = [
    Icon("ID_BOOKLET_RESULT", "table"),
    Icon("ID_BOOKLET_STATISTICS", "data_histogram"),
    Icon("ID_BOOKLET_SQL_PLAN", "text_bullet_list_tree"),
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
    Icon("ID_GRID_OPEN_WITH_IE", "globe", BLUE),
    Icon("ID_GRID_OPEN_WITH_EXCEL", "document_table", EXCEL_GREEN),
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
    def __init__(self, folder: Path):
        self._font_path = str(folder / "FluentSystemIcons-Regular.ttf")
        codes = json.loads((folder / "FluentSystemIcons-Regular.json").read_text(encoding="utf-8"))
        self._codes: dict[tuple[str, int], int] = {}
        for key, code in codes.items():
            match = re.fullmatch(r"ic_fluent_(.+)_(\d+)_regular", key)
            if match:
                self._codes[(match.group(1), int(match.group(2)))] = code
        self._fonts: dict[int, ImageFont.FreeTypeFont] = {}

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


def solid(colour: tuple[int, int, int], alpha: Image.Image) -> Image.Image:
    image = Image.new("RGBA", alpha.size, colour + (0,))
    image.putalpha(alpha)
    return image


def render(font: GlyphFont, icon: Icon, size: int) -> Image.Image:
    if icon.glyph is None:
        return Image.new("RGBA", (size, size), (0, 0, 0, 0))

    image = solid(icon.colour, font.mask(icon.glyph, size, size))
    if icon.badge is None:
        return image

    badge_size = BADGE_SIZE[size]
    offset = size - badge_size
    badge = Image.new("L", (size, size), 0)
    badge.paste(font.mask(icon.badge, BADGE_DESIGN[size], badge_size), (offset, offset))

    # A one pixel gap around the badge keeps it readable over the strokes of the main glyph.
    gap = badge.filter(ImageFilter.MaxFilter(3))
    image.putalpha(ImageChops.subtract(image.getchannel("A"), gap))
    return Image.alpha_composite(image, solid(icon.badge_colour, badge))


def write_strip(font: GlyphFont, name: str, icons: list[Icon], size: int) -> Path:
    strip = Image.new("RGBA", (size * len(icons), size), (0, 0, 0, 0))
    for index, icon in enumerate(icons):
        strip.alpha_composite(render(font, icon, size), (index * size, 0))
    suffix = "" if size == 16 else str(size)
    path = RES_DIR / f"{name}{suffix}.bmp"
    # Pillow writes RGBA as a 32-bit BI_RGB bitmap with straight alpha, which CMFCToolBarImages
    # premultiplies itself and ImageList_Add accepts as is.
    strip.save(path, format="BMP")
    return path


def main(argv: list[str]) -> int:
    if len(argv) != 2:
        print(__doc__)
        return 2
    font = GlyphFont(Path(argv[1]))
    for name, icons, sizes in STRIPS:
        for size in sizes:
            print(write_strip(font, name, icons, size))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
