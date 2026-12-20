#!/usr/bin/env python3
"""Render the illustrated user guide to PDF."""

import re
from html import escape
from pathlib import Path
from urllib.parse import unquote

from markdown_it import MarkdownIt
from reportlab.lib import colors
from reportlab.lib.enums import TA_LEFT
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle, getSampleStyleSheet
from reportlab.platypus import (
    Image, Paragraph, Preformatted, SimpleDocTemplate, Spacer, Table, TableStyle,
)

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "docs/benutzeranleitung.md"
OUTPUT = SOURCE.with_suffix(".pdf")
STYLES = getSampleStyleSheet()
STYLES.add(ParagraphStyle(
    "Manual", fontName="Helvetica", fontSize=10, leading=14,
    spaceAfter=8, alignment=TA_LEFT,
))
STYLES.add(ParagraphStyle(
    "Cell", parent=STYLES["Manual"], fontSize=8.5, leading=12, spaceAfter=0,
))
STYLES.add(ParagraphStyle(
    "List", parent=STYLES["Manual"], leftIndent=15, bulletIndent=1, spaceAfter=5,
))
STYLES.add(ParagraphStyle(
    "Example", fontName="Courier", fontSize=7.5, leading=10, leftIndent=8,
))
STYLES["Title"].textColor = colors.black
for level in range(1, 4):
    STYLES[f"Heading{level}"].textColor = colors.black


def markup(tokens):
    result = []
    for token in tokens or []:
        if token.type == "text":
            result.append(escape(token.content))
        elif token.type == "code_inline":
            result.append(f'<font name="Courier">{escape(token.content)}</font>')
        elif token.type in ("softbreak", "hardbreak"):
            result.append(" " if token.type == "softbreak" else "<br/>")
        elif token.type in ("strong_open", "strong_close", "em_open", "em_close"):
            tag = "b" if token.type.startswith("strong") else "i"
            result.append(f"<{'' if token.type.endswith('_open') else '/'}{tag}>")
        elif token.type == "link_open":
            href = token.attrGet("href")
            if href.startswith("#"):
                href = unquote(href)
            result.append(f'<link href="{escape(href, quote=True)}">')
        elif token.type == "link_close":
            result.append("</link>")
        else:
            raise ValueError(f"Unsupported inline token: {token.type}")
    return "".join(result)


def footer(canvas, document):
    canvas.saveState()
    canvas.setStrokeColor(colors.black)
    canvas.line(42, 37, A4[0]-42, 37)
    canvas.setFont("Helvetica", 8)
    canvas.drawString(42, 24, "Benutzeranleitung | Bedienung und Einstellungen")
    canvas.drawRightString(A4[0]-42, 24, f"Seite {document.page}")
    canvas.restoreState()


def main():
    tokens = MarkdownIt("commonmark").enable("table").parse(
        SOURCE.read_text(encoding="utf-8")
    )
    story = []
    width = A4[0]-84
    index = 0
    lists = []
    bullet = None
    while index < len(tokens):
        token = tokens[index]
        if token.type == "heading_open":
            content = tokens[index+1]
            level = int(token.tag[1:])
            anchor = re.sub(r"[^\w -]", "", content.content.lower()).replace(" ", "-")
            style = STYLES["Title" if level == 1 else f"Heading{min(level-1, 3)}"]
            story.append(Paragraph(f'<a name="{anchor}"/>'+markup(content.children), style))
            index += 3
            continue
        if token.type in ("bullet_list_open", "ordered_list_open"):
            lists.append(None if token.type == "bullet_list_open" else int(token.attrGet("start") or 1))
        elif token.type in ("bullet_list_close", "ordered_list_close"):
            lists.pop()
        elif token.type == "list_item_open":
            bullet = "\u2022" if lists[-1] is None else f"{lists[-1]}."
            if lists[-1] is not None:
                lists[-1] += 1
        elif token.type == "paragraph_open":
            content = tokens[index+1]
            if any(item.type == "link_open" and item.attrGet("href") == OUTPUT.name
                   for item in content.children or []):
                index += 3
                continue
            images = [item for item in content.children or [] if item.type == "image"]
            if images:
                for item in images:
                    image = Image(str(SOURCE.parent / item.attrGet("src")))
                    scale = min(1, width/image.imageWidth)
                    image.drawWidth = image.imageWidth*scale
                    image.drawHeight = image.imageHeight*scale
                    before, after = Spacer(1, 7), Spacer(1, 7)
                    before.keepWithNext = image.keepWithNext = after.keepWithNext = True
                    story.extend([before, image, after])
            else:
                story.append(Paragraph(
                    markup(content.children), STYLES["List" if bullet else "Manual"],
                    bulletText=bullet,
                ))
            bullet = None
            index += 3
            continue
        elif token.type == "table_open":
            rows = []
            index += 1
            while tokens[index].type != "table_close":
                if tokens[index].type == "tr_open":
                    rows.append([])
                elif tokens[index].type == "inline":
                    rows[-1].append(Paragraph(markup(tokens[index].children), STYLES["Cell"]))
                index += 1
            table = Table(rows, colWidths=[width*0.39, width*0.61], repeatRows=1, hAlign="LEFT")
            table.setStyle(TableStyle([
                ("VALIGN", (0, 0), (-1, -1), "TOP"),
                ("BACKGROUND", (0, 0), (-1, 0), colors.HexColor("#eeeeee")),
                ("LINEBELOW", (0, 0), (-1, 0), 0.6, colors.black),
                ("LINEBELOW", (0, 1), (-1, -1), 0.25, colors.HexColor("#aaaaaa")),
                ("LEFTPADDING", (0, 0), (-1, -1), 7),
                ("RIGHTPADDING", (0, 0), (-1, -1), 7),
                ("TOPPADDING", (0, 0), (-1, -1), 6),
                ("BOTTOMPADDING", (0, 0), (-1, -1), 6),
            ]))
            story.extend([table, Spacer(1, 10)])
        elif token.type == "fence":
            # Example text. The built-in PDF fonts have no emoji: characters
            # outside their character set are left out here.
            text = token.content.rstrip("\n").encode("cp1252", "ignore").decode("cp1252")
            lines = [re.sub(r"  +", " ", line) for line in text.split("\n")]
            story.extend([Preformatted("\n".join(lines), STYLES["Example"], maxLineLength=92),
                          Spacer(1, 8)])
        elif token.type not in ("list_item_close",):
            raise ValueError(f"Unsupported block token: {token.type}")
        index += 1
    document = SimpleDocTemplate(
        str(OUTPUT), pagesize=A4, leftMargin=42, rightMargin=42,
        topMargin=40, bottomMargin=48, title="Benutzeranleitung",
        author="xiaoBreezeGSflat", subject="WLAN-Einstellungen und Displayanzeigen",
    )
    document.build(story, onFirstPage=footer, onLaterPages=footer)
    print(OUTPUT)


if __name__ == "__main__":
    main()
