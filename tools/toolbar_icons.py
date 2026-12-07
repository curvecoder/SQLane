"""Generates the 32-bit toolbar bitmaps, image lists and pane icons of SQLTools from the Fluent UI System
Icons font.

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

The image lists of the lists and trees (IMAGE_LISTS) are indexed by position too, through the constants
named in the comment above each of them; each keeps the cell size and the width of the original bitmap
it replaces, so that the code which cuts it finds the same number of images. The pane and button icons
(PANE_ICONS) hold one image per small icon size of 100 to 200 %. The letters of the constraint keys are
drawn with Segoe UI Bold from the Windows fonts folder.
"""

import json
import os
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
BROWN = (141, 85, 36)
NEUTRAL = (150, 150, 150)

# Oracle object types, the same in the object list, the object viewer, the code outline and the
# autocompletion (roadmap item 8). Each type also has its own glyph, so that the colour is never the only
# difference between two types.
TABLE = BLUE
VIEW = TEAL
PLSQL = VIOLET  # procedure, function, package and type
TRIGGER = AMBER
INDEX = BROWN
# Sequence, synonym, grantee and constraint keep the grey outline of the neutral family.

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
    # Letter drawn in the upper left corner: C, P, U and F tell the four constraint keys apart.
    letter: str | None = None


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
BADGE_SIZE = {16: 10, 20: 12, 24: 14, 32: 18}
BADGE_DESIGN = {16: 12, 20: 12, 24: 16, 32: 20}

LETTER_FONT = Path(os.environ.get("WINDIR", "C:/Windows")) / "Fonts" / "segoeuib.ttf"
LETTER_EM = 0.62  # em size of the letter in pixels per pixel of icon: its capital is under half the icon
LETTERED_GLYPH = 0.75  # side of the glyph of a lettered icon, in pixels per pixel of icon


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


def add_badge(fonts: GlyphFonts, image: Image.Image, icon: Icon, size: int) -> Image.Image:
    badge_size = BADGE_SIZE[size]
    offset = size - badge_size
    badge = Image.new("L", (size, size), 0)
    badge.paste(fonts.outline.mask(icon.badge, BADGE_DESIGN[size], badge_size), (offset, offset))
    return overlay(image, badge, icon.badge_colour)


def overlay(image: Image.Image, mark: Image.Image, colour: Colour) -> Image.Image:
    # A one pixel gap around the mark keeps it readable over the strokes of the main glyph.
    gap = mark.filter(ImageFilter.MaxFilter(3))
    image.putalpha(ImageChops.subtract(image.getchannel("A"), gap))
    return Image.alpha_composite(image, solid(colour, mark))


def add_letter(image: Image.Image, icon: Icon, size: int, style: str) -> Image.Image:
    font = ImageFont.truetype(str(LETTER_FONT), round(size * LETTER_EM))
    left, top, _, _ = font.getbbox(icon.letter)
    letter = Image.new("L", (size, size), 0)
    ImageDraw.Draw(letter).text((-left, -top), icon.letter, fill=255, font=font)
    _, outline = TONE_STYLES[style](icon)
    return overlay(image, letter, outline)


def render(fonts: GlyphFonts, icon: Icon, size: int, style: str = DEFAULT_STYLE) -> Image.Image:
    if icon.glyph is None:
        return Image.new("RGBA", (size, size), (0, 0, 0, 0))

    if icon.letter is not None:
        # The glyph moves to the lower right corner to leave the upper left one to the letter: drawn over
        # the full-size glyph, the letter would cut its strokes.
        glyph_size = round(size * LETTERED_GLYPH)
        image = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        image.alpha_composite(render_glyph(fonts, icon, glyph_size, style), (size - glyph_size, size - glyph_size))
        return add_letter(image, icon, size, style)

    image = render_glyph(fonts, icon, size, style)
    if icon.badge is not None:
        image = add_badge(fonts, image, icon, size)
    return image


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


def styled_path(path: Path, style: str) -> Path:
    """The file of a style: the original name for B, then Strong or Mono in the case of the name."""
    suffix = FILE_SUFFIXES[style]
    if not suffix:
        return path
    if "_" in path.stem or path.stem.islower():
        suffix = "_" + suffix.lower()
    return path.with_name(f"{path.stem}{suffix}{path.suffix}")


def fit_window(low: int, high: int, cell: int, size: int) -> int:
    """Start of the cell-long window of 0..size that holds low..high, as centred on it as possible."""
    centred = (low + high - cell) // 2
    return max(max(0, high - cell), min(centred, min(low, size - cell)))


def fit(image: Image.Image, width: int, height: int) -> Image.Image:
    """A glyph drawn in a square, brought to a smaller cell. Fluent keeps a margin around its glyphs: the
    cell crops that margin where the glyph allows it and is only scaled down where it does not, so that
    the strokes stay on whole pixels."""
    size = image.width
    if (width, height) == (size, size):
        return image
    box = image.getchannel("A").getbbox()
    if box is None:
        return Image.new("RGBA", (width, height), (0, 0, 0, 0))
    if box[2] - box[0] > width or box[3] - box[1] > height:
        return image.resize((width, height), Image.Resampling.LANCZOS)
    left = fit_window(box[0], box[2], width, size)
    top = fit_window(box[1], box[3], height, size)
    return image.crop((left, top, left + width, top + height))


@dataclass(frozen=True)
class ImageList:
    """A bitmap of images cut by position: the code names the index of each image."""

    path: Path
    cell: tuple[int, int]
    # Width of the original bitmap. The code counts the images as width / cell width: a strip a few
    # pixels wider than its images keeps that width, so the count stays the same.
    width: int
    icons: list[Icon]


def render_image_list(fonts: GlyphFonts, images: ImageList, style: str) -> Image.Image:
    width, height = images.cell
    strip = Image.new("RGBA", (images.width, height), (0, 0, 0, 0))
    for index, icon in enumerate(images.icons):
        cell = fit(render(fonts, icon, IMAGE_LIST_DESIGN, style), width, height)
        strip.alpha_composite(cell, (index * width, 0))
    return strip


def write_image_list(fonts: GlyphFonts, images: ImageList, style: str) -> Path:
    path = styled_path(images.path, style)
    render_image_list(fonts, images, style).save(path, format="BMP")
    return path


def render_icon_sizes(fonts: GlyphFonts, icon: Icon, style: str) -> list[Image.Image]:
    return [render(fonts, icon, size, style) for size in ICON_SIZES]


def write_icon(fonts: GlyphFonts, path: Path, icon: Icon, style: str) -> Path:
    target = styled_path(path, style)
    images = render_icon_sizes(fonts, icon, style)
    # Each size is drawn at its own design size rather than scaled down from the largest.
    images[-1].save(target, format="ICO", sizes=[image.size for image in images], append_images=images[:-1],
                    bitmap_format="bmp")
    return target


APP_RES_DIR = RES_DIR
EDITOR_RES_DIR = RES_DIR.parent / "OpenEditor" / "res"

# The image lists are drawn from the 16 px glyphs: LoadScaledImageList enlarges them to the screen.
IMAGE_LIST_DESIGN = 16
# The small icon of the panes and buttons is 16 px at 100 %, 20 at 125 %, 24 at 150 % and 32 at 200 %.
ICON_SIZES = (16, 20, 24, 32)

UNUSED = Icon("unused", None)


def constraint_key(letter: str) -> Icon:
    return Icon(f"{letter} constraint", "key", letter=letter)


def body(icon: Icon) -> Icon:
    """The body of a package or of a type: its specification with a code badge."""
    return Icon(f"{icon.command} body", icon.glyph, icon.colour, badge="code", badge_colour=GREY)


FUNCTION = Icon("function", "math_formula", PLSQL)
PROCEDURE = Icon("procedure", "code_block", PLSQL)
PACKAGE = Icon("package", "box", PLSQL)
TYPE = Icon("type", "shapes", PLSQL)
TABLE_ICON = Icon("table", "table", TABLE)
CLUSTER = Icon("cluster", "table_multiple", TABLE)
VIEW_ICON = Icon("view", "eye", VIEW)
TRIGGER_ICON = Icon("trigger", "flash", TRIGGER)
INDEX_ICON = Icon("index", "arrow_sort_down_lines", INDEX)
SEQUENCE = Icon("sequence", "text_number_list_ltr")
SYNONYM = Icon("synonym", "tag")
DB_LINK = Icon("database link", "server_link", TEAL)
FOLDER = Icon("folder", "folder", AMBER)
OPEN_FOLDER = Icon("open folder", "folder_open", AMBER)
INFO = Icon("information", "info", BLUE, mono_colour=BLUE)
ERROR = Icon("error", "error_circle", RED, mono_colour=RED)

# IDB_DB_OBJ, indexed by IDB_DB_OBJ_IMAGE_INDEX (DatabaseBrowser/DbBrowserList.h): the object list and its
# tabs, and the invalid objects.
DB_OBJECTS = ImageList(APP_RES_DIR / "db_obj_list.bmp", (16, 16), 415, [
    FUNCTION,
    PROCEDURE,
    PACKAGE,
    body(PACKAGE),
    TRIGGER_ICON,
    VIEW_ICON,
    TABLE_ICON,
    SEQUENCE,
    SYNONYM,
    Icon("grantee", "person"),
    CLUSTER,
    DB_LINK,
    Icon("snapshot (materialized view)", "camera", VIEW),
    Icon("snapshot log", "camera", VIEW, badge="history", badge_colour=GREY),
    TYPE,
    body(TYPE),
    INDEX_ICON,
    constraint_key("C"),
    constraint_key("P"),
    constraint_key("U"),
    constraint_key("F"),
    Icon("recycle bin", "delete"),
    Icon("invalid object", "error_circle", RED, mono_colour=RED),
    Icon("java", "drink_coffee"),
    UNUSED,
])

# IDB_DB_OBJ_STATE_V2, the state images of the object list: getStateImageIndex returns 1 for an invalid
# object, 2 for a disabled one or a synonym without target, 3 for an invalid and disabled trigger. The
# other cells are not shown; they keep the shapes of the original.
DB_OBJECT_STATES = ImageList(APP_RES_DIR / "db_obj_state_list_v2.bmp", (16, 16), 231, [
    Icon("valid", "checkmark_circle", GREEN, mono_colour=GREEN),
    Icon("invalid", "error_circle", RED, mono_colour=RED),
    Icon("disabled", "prohibited"),
    Icon("invalid and disabled", "error_circle", RED, badge="prohibited", badge_colour=GREY, mono_colour=RED),
    Icon("locked", "lock_closed"),
    Icon("half", "circle_half_fill"),
    Icon("forbidden", "prohibited", RED, mono_colour=RED),
    Icon("red dot", "circle", RED, mono_colour=RED),
    Icon("half", "circle_half_fill"),
    Icon("half red", "circle_half_fill", RED, mono_colour=RED),
    Icon("red dot", "circle", RED, mono_colour=RED),
    Icon("triangle", "triangle"),
    Icon("red triangle", "triangle", RED, mono_colour=RED),
    UNUSED,
])

# IDB_SQL_GENERAL_LIST, indexed by IDB_SQL_GENERAL_LIST_INDEX (DatabaseBrowser/ObjectTree_Builder.h): the
# object viewer and the autocompletion. Cells 19 to 22 and 27 have no constant; they keep the meaning of
# their original drawing.
SQL_GENERAL = ImageList(APP_RES_DIR / "sql_gen_list.bmp", (16, 15), 560, [
    FOLDER,
    OPEN_FOLDER,
    TABLE_ICON,
    CLUSTER,
    DB_LINK,
    INDEX_ICON,
    PACKAGE,
    SEQUENCE,
    SYNONYM,
    TRIGGER_ICON,
    VIEW_ICON,
    Icon("schema", "database", TEAL),
    FUNCTION,
    PROCEDURE,
    Icon("column", "column_triple", TABLE),
    constraint_key("C"),
    constraint_key("P"),
    constraint_key("U"),
    constraint_key("F"),
    Icon("sort ascending", "text_sort_ascending"),
    Icon("down to the end", "arrow_download"),
    Icon("cycle", "arrow_sync"),
    Icon("up and down", "arrow_sort"),
    Icon("grant", "shield_checkmark"),
    body(PACKAGE),
    TYPE,
    body(TYPE),
    Icon("stop", "prohibited", RED, mono_colour=RED),
    Icon("unknown", "question_circle"),
    Icon("parameter in", "arrow_right", BLUE, mono_colour=BLUE),
    Icon("parameter out", "arrow_left", BLUE, mono_colour=BLUE),
    Icon("parameter in out", "arrow_bidirectional_left_right", BLUE, mono_colour=BLUE),
    Icon("partition", "table_cells_split", TABLE),
    UNUSED,
    UNUSED,
])

# IDB_PANE_ICONS: rows of the output pane (COutputView::PutError 4, PutMessage 2, PutDbmsMessage 5), of
# the statistics pane (6) and the collapsed and expanded nodes of the plan (ExplainPlanSource 0 and 1).
PANE_ROWS = ImageList(APP_RES_DIR / "pane_list.bmp", (16, 15), 113, [
    FOLDER,
    OPEN_FOLDER,
    INFO,
    Icon("warning", "warning", AMBER, mono_colour=AMBER),
    ERROR,
    Icon("DBMS output", "text_description"),
    Icon("statistic", "data_histogram", VIOLET),
])

# IDB_FIND_FILES, the results of Find in Files (CGrepView): file on disk 0, in memory 4, message 1,
# error 3 and matching line 2.
FIND_FILES = ImageList(APP_RES_DIR / "find_files_list.bmp", (14, 14), 70, [
    Icon("file", "document"),
    INFO,
    Icon("match", "arrow_right", GREEN, mono_colour=GREEN),
    ERROR,
    Icon("file in memory", "document_edit", BLUE),
])

# IDB_CODE_OUTLINE, indexed by OutlineTypeToImageIndex (OpenEditor/CodeOutlineWnd.cpp). Cells 8 to 10 held
# the select, from and where clauses before 13 and 14; the cells after 15 were blank.
SELECT_CLAUSE = Icon("select clause", "text_bullet_list_ltr", GREEN)
CODE_OUTLINE = ImageList(EDITOR_RES_DIR / "code_outline.bmp", (16, 16), 415, [
    FOLDER,
    OPEN_FOLDER,
    FUNCTION,
    PROCEDURE,
    PACKAGE,
    body(PACKAGE),
    TYPE,
    body(TYPE),
    SELECT_CLAUSE,
    Icon("from clause", "table", TABLE),
    Icon("where clause", "filter"),
    Icon("item", "circle_small"),
    Icon("text", "document_text"),
    SELECT_CLAUSE,
    Icon("from and where clauses", "text_align_left", BLUE),
    Icon("clause", "text_align_left", RED),
] + [UNUSED] * 9)

IMAGE_LISTS = [DB_OBJECTS, DB_OBJECT_STATES, SQL_GENERAL, PANE_ROWS, FIND_FILES, CODE_OUTLINE]

# The icons of the docking panes (CMainFrame) and of the buttons of the object list (DbSourceWnd).
PANE_ICONS = [
    (APP_RES_DIR / "as_list_btn.ico", Icon("list", "list")),
    (APP_RES_DIR / "as_report_btn.ico", Icon("details", "table_simple")),
    (APP_RES_DIR / "Invalid_btn.ico", Icon("invalid objects", "document_error", RED, mono_colour=RED)),
    (APP_RES_DIR / "valid_btn.ico", Icon("valid objects", "document_checkmark", GREEN, mono_colour=GREEN)),
    (APP_RES_DIR / "filter.ico", Icon("filter", "filter")),
    (APP_RES_DIR / "settings.ico", Icon("settings", "settings")),
    (APP_RES_DIR / "refresh.ico", Icon("refresh", "arrow_clockwise")),
    (APP_RES_DIR / "ObjectViewer.ico", Icon("object viewer", "database_search", TEAL)),
    (APP_RES_DIR / "ObjectList.ico", Icon("object list", "document_database", TEAL)),
    (APP_RES_DIR / "properties.ico", Icon("properties", "text_bullet_list_square")),
    (APP_RES_DIR / "FindInFiles.ico", Icon("find in files", "folder_search", AMBER)),
    (APP_RES_DIR / "OpenFiles.ico", Icon("open files", "document_multiple", BLUE)),
    (APP_RES_DIR / "CodeOutline.ico", Icon("code outline", "list_bar_tree")),
    (APP_RES_DIR / "Snippets.ico", Icon("snippets", "text_expand")),
]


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
        for images in IMAGE_LISTS:
            print(write_image_list(fonts, images, style))
        for path, icon in PANE_ICONS:
            print(write_icon(fonts, path, icon, style))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
