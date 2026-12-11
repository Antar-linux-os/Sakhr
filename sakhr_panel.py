#!/usr/bin/env python3
# Sakhr panel - throwaway measurement prototype (NOT production code).
# Qt6 Widgets, RTL, grey palette. Measures itself and writes metrics JSON.
import json, os, sys, time
from PyQt6.QtCore import Qt, QTimer, QElapsedTimer, QRectF, QPointF, QSize, QLocale
from PyQt6.QtGui import (QPainter, QColor, QFont, QPen, QBrush, QPainterPath,
                         QLinearGradient, QFontDatabase)
from PyQt6.QtWidgets import (QApplication, QWidget, QVBoxLayout, QHBoxLayout,
                             QLineEdit, QLabel, QPushButton, QSlider, QCheckBox,
                             QGraphicsDropShadowEffect, QListWidget, QListWidgetItem,
                             QFrame, QSizePolicy)
from PyQt6.QtNetwork import QLocalServer, QLocalSocket

OUT = os.environ.get("SAKHR_METRICS", "/tmp/sakhr-panel/metrics.json")
CTL = os.environ.get("SAKHR_CTL", "/tmp/sakhr-panel/ctl.sock")

T0 = QElapsedTimer(); T0.start()

BG      = QColor(23, 24, 26)
PANEL   = QColor(25, 26, 28)
TILE    = QColor(37, 39, 42)
TILE_HI = QColor(48, 52, 57)
TEXT    = QColor(230, 230, 230)
MUTED   = QColor(154, 160, 166)
LINE    = QColor(52, 56, 61)

APPS = [
    ("الملفات", "files"), ("المتصفح", "browser"), ("الموسيقى", "music"),
    ("الطرفية", "term"), ("الإعدادات", "settings"), ("المتجر", "store"),
    ("آلة حاسبة", "calc"), ("المفكرة", "notes"), ("الطابعات", "print"),
    ("مستكشف الأقراص", "disk"), ("الآلة الحاسبة العلمية", "calc"),
    ("مدير المهام", "task"), ("لقطة الشاشة", "shot"), ("الطقس", "weather"),
]


def icon_pixmap_kind(kind):
    return kind


def draw_icon(p: QPainter, kind, r: QRectF, col: QColor):
    """Cheap vector glyphs so the prototype needs no icon theme."""
    p.save()
    p.setRenderHint(QPainter.RenderHint.Antialiasing, True)
    pen = QPen(col); pen.setWidthF(max(1.4, r.width() * 0.055))
    pen.setCapStyle(Qt.PenCapStyle.RoundCap); pen.setJoinStyle(Qt.PenJoinStyle.RoundJoin)
    p.setPen(pen); p.setBrush(Qt.BrushStyle.NoBrush)
    x, y, w, h = r.x(), r.y(), r.width(), r.height()
    if kind == "files":
        path = QPainterPath(); path.moveTo(x + w*0.08, y + h*0.78)
        path.lineTo(x + w*0.08, y + h*0.26); path.lineTo(x + w*0.42, y + h*0.26)
        path.lineTo(x + w*0.52, y + h*0.40); path.lineTo(x + w*0.92, y + h*0.40)
        path.lineTo(x + w*0.92, y + h*0.78); path.closeSubpath()
        p.drawPath(path)
    elif kind == "browser":
        p.drawEllipse(QRectF(x + w*0.12, y + h*0.12, w*0.76, h*0.76))
        p.drawLine(QPointF(x + w*0.12, y + h*0.5), QPointF(x + w*0.88, y + h*0.5))
        p.drawEllipse(QRectF(x + w*0.34, y + h*0.12, w*0.32, h*0.76))
    elif kind == "music":
        p.drawLine(QPointF(x + w*0.68, y + h*0.18), QPointF(x + w*0.68, y + h*0.66))
        p.drawLine(QPointF(x + w*0.68, y + h*0.18), QPointF(x + w*0.86, y + h*0.14))
        p.drawLine(QPointF(x + w*0.86, y + h*0.14), QPointF(x + w*0.86, y + h*0.60))
        p.setBrush(QBrush(col)); p.drawEllipse(QRectF(x + w*0.52, y + h*0.60, w*0.18, h*0.16))
        p.drawEllipse(QRectF(x + w*0.70, y + h*0.54, w*0.18, h*0.16))
    elif kind == "term":
        p.drawRoundedRect(QRectF(x + w*0.08, y + h*0.16, w*0.84, h*0.68), w*0.10, w*0.10)
        p.drawLine(QPointF(x + w*0.26, y + h*0.40), QPointF(x + w*0.40, y + h*0.52))
        p.drawLine(QPointF(x + w*0.40, y + h*0.52), QPointF(x + w*0.26, y + h*0.64))
        p.drawLine(QPointF(x + w*0.48, y + h*0.64), QPointF(x + w*0.70, y + h*0.64))
    elif kind == "settings":
        p.drawEllipse(QRectF(x + w*0.30, y + h*0.30, w*0.40, h*0.40))
        for a in range(0, 360, 45):
            import math
            rad = math.radians(a)
            cx, cy = x + w*0.5, y + h*0.5
            p.drawLine(QPointF(cx + math.cos(rad)*w*0.24, cy + math.sin(rad)*h*0.24),
                       QPointF(cx + math.cos(rad)*w*0.38, cy + math.sin(rad)*h*0.38))
    elif kind == "store":
        path = QPainterPath(); path.moveTo(x + w*0.20, y + h*0.36)
        path.lineTo(x + w*0.80, y + h*0.36); path.lineTo(x + w*0.74, y + h*0.84)
        path.lineTo(x + w*0.26, y + h*0.84); path.closeSubpath()
        p.drawPath(path)
        p.drawArc(QRectF(x + w*0.34, y + h*0.18, w*0.32, h*0.30), 0, 180 * 16)
    elif kind == "clock":
        p.drawEllipse(QRectF(x + w*0.10, y + h*0.10, w*0.80, h*0.80))
        p.drawLine(QPointF(x + w*0.5, y + h*0.5), QPointF(x + w*0.5, y + h*0.26))
        p.drawLine(QPointF(x + w*0.5, y + h*0.5), QPointF(x + w*0.68, y + h*0.58))
    elif kind == "grid":
        for cx in (0.16, 0.56):
            for cy in (0.16, 0.56):
                p.drawRoundedRect(QRectF(x + w*cx, y + h*cy, w*0.28, h*0.28), w*0.06, w*0.06)
    elif kind == "hash":
        p.drawLine(QPointF(x + w*0.38, y + h*0.14), QPointF(x + w*0.30, y + h*0.86))
        p.drawLine(QPointF(x + w*0.66, y + h*0.14), QPointF(x + w*0.58, y + h*0.86))
        p.drawLine(QPointF(x + w*0.16, y + h*0.38), QPointF(x + w*0.84, y + h*0.38))
        p.drawLine(QPointF(x + w*0.12, y + h*0.64), QPointF(x + w*0.80, y + h*0.64))
    elif kind == "search":
        p.drawEllipse(QRectF(x + w*0.12, y + h*0.12, w*0.56, h*0.56))
        p.drawLine(QPointF(x + w*0.66, y + h*0.66), QPointF(x + w*0.90, y + h*0.90))
    elif kind == "power":
        p.drawArc(QRectF(x + w*0.16, y + h*0.18, w*0.68, h*0.68), 60 * 16, 240 * 16)
        p.drawLine(QPointF(x + w*0.5, y + h*0.10), QPointF(x + w*0.5, y + h*0.46))
    elif kind == "restart":
        p.drawArc(QRectF(x + w*0.16, y + h*0.16, w*0.68, h*0.68), 30 * 16, 280 * 16)
        path = QPainterPath(); path.moveTo(x + w*0.80, y + h*0.14)
        path.lineTo(x + w*0.80, y + h*0.36); path.lineTo(x + w*0.58, y + h*0.36)
        p.drawPath(path)
    elif kind == "lock":
        p.drawRoundedRect(QRectF(x + w*0.22, y + h*0.44, w*0.56, h*0.40), w*0.08, w*0.08)
        p.drawArc(QRectF(x + w*0.32, y + h*0.14, w*0.36, h*0.44), 0, 180 * 16)
    elif kind == "palm":
        cx, cy = x + w*0.5, y + h*0.5
        p.setBrush(QBrush(col))
        p.drawRoundedRect(QRectF(cx - w*0.045, cy - h*0.02, w*0.09, h*0.40), w*0.04, w*0.04)
        for dx, dy in ((-0.34, -0.10), (-0.20, -0.26), (0.0, -0.32), (0.20, -0.26), (0.34, -0.10)):
            path = QPainterPath(); path.moveTo(cx, cy - h*0.02)
            path.quadTo(cx + w*dx*0.6, cy + h*dy*0.8, cx + w*dx, cy + h*dy)
            p.setBrush(Qt.BrushStyle.NoBrush); p.drawPath(path)
    elif kind == "wifi":
        for i, s in enumerate((0.30, 0.52, 0.74)):
            p.drawArc(QRectF(x + w*0.5 - w*s*0.5, y + h*0.5 - h*s*0.5, w*s, h*s), 40 * 16, 100 * 16)
        p.setBrush(QBrush(col)); p.drawEllipse(QRectF(x + w*0.44, y + h*0.68, w*0.12, h*0.12))
    elif kind == "volume":
        path = QPainterPath(); path.moveTo(x + w*0.14, y + h*0.40)
        path.lineTo(x + w*0.32, y + h*0.40); path.lineTo(x + w*0.52, y + h*0.20)
        path.lineTo(x + w*0.52, y + h*0.80); path.lineTo(x + w*0.32, y + h*0.60)
        path.lineTo(x + w*0.14, y + h*0.60); path.closeSubpath(); p.drawPath(path)
        p.drawArc(QRectF(x + w*0.40, y + h*0.30, w*0.40, h*0.40), -60 * 16, 120 * 16)
    else:
        p.drawEllipse(QRectF(x + w*0.2, y + h*0.2, w*0.6, h*0.6))
    p.restore()


def soft_shadow(w, blur=28, dy=6, alpha=170):
    e = QGraphicsDropShadowEffect(w)
    e.setBlurRadius(blur); e.setOffset(0, dy); e.setColor(QColor(0, 0, 0, alpha))
    w.setGraphicsEffect(e)


class Glyph(QWidget):
    def __init__(self, kind, size=18, color=None, parent=None):
        super().__init__(parent)
        self.kind, self.color = kind, color or MUTED
        self.setFixedSize(size, size)

    def paintEvent(self, e):
        p = QPainter(self)
        draw_icon(p, self.kind, QRectF(0, 0, self.width(), self.height()), self.color)
        p.end()


class IconTile(QWidget):
    def __init__(self, label, kind, parent=None):
        super().__init__(parent)
        self.label, self.kind = label, kind
        self.setFixedSize(58, 76)
        self.selected = False
        self.hover = False
        self.setCursor(Qt.CursorShape.PointingHandCursor)

    def enterEvent(self, e): self.hover = True; self.update()
    def leaveEvent(self, e): self.hover = False; self.update()
    def paintEvent(self, e):
        p = QPainter(self); p.setRenderHint(QPainter.RenderHint.Antialiasing, True)
        r = QRectF(2, 2, 54, 54)
        if self.selected:
            p.setBrush(QBrush(TILE_HI)); p.setPen(QPen(QColor(88, 94, 101), 1)); p.drawRoundedRect(r, 12, 12)
        elif self.hover:
            p.setBrush(QBrush(QColor(45, 48, 52))); p.setPen(Qt.PenStyle.NoPen); p.drawRoundedRect(r, 12, 12)
        else:
            p.setBrush(QBrush(QColor(31, 33, 36))); p.setPen(Qt.PenStyle.NoPen); p.drawRoundedRect(r, 12, 12)
        draw_icon(p, self.kind, QRectF(r.x() + 13, r.y() + 13, 28, 28), TEXT if self.selected else QColor(214, 217, 220))
        f = QFont("Noto Sans Arabic"); f.setPixelSize(11); p.setFont(f)
        p.setPen(QPen(TEXT if self.selected else MUTED))
        p.drawText(QRectF(0, 56, 58, 18), int(Qt.AlignmentFlag.AlignHCenter | Qt.AlignmentFlag.AlignTop), self.label)
        p.end()

    def mouseReleaseEvent(self, e):
        for t in self.parent().findChildren(IconTile):
            t.selected = (t is self); t.update()


class StartMenu(QWidget):
    def __init__(self, panel):
        super().__init__(None, Qt.WindowType.Popup | Qt.WindowType.FramelessWindowHint)
        self.panel = panel
        self.setAttribute(Qt.WidgetAttribute.WA_TranslucentBackground)
        self.setLayoutDirection(Qt.LayoutDirection.RightToLeft)
        self.first_paint = None
        self.pending = False
        self.open_timer = QElapsedTimer()

        body = QWidget(self)
        body.setObjectName("body")
        body.setStyleSheet("""
            #body { background: #1e1f21; border: 1px solid #34383d; border-radius: 14px; }
            QLabel { color: #e6e6e6; }
            QLineEdit { background: #2a2c30; border: 1px solid #3a3e44; border-radius: 9px;
                        padding: 7px 10px; color: #e6e6e6; selection-background-color: #3d444b; }
            QListWidget { background: transparent; border: none; color: #e6e6e6; }
            QListWidget::item { padding: 4px 6px; border-radius: 8px; }
            QListWidget::item:selected { background: #34383d; }
        """)
        outer = QVBoxLayout(self); outer.setContentsMargins(0, 0, 0, 0); outer.addWidget(body)
        v = QVBoxLayout(body); v.setContentsMargins(14, 12, 14, 12); v.setSpacing(8)

        head = QHBoxLayout(); head.setSpacing(8)
        title = QLabel("صخر"); f = QFont("Noto Sans Arabic"); f.setPixelSize(20); f.setWeight(QFont.Weight.DemiBold)
        title.setFont(f)
        ver = QLabel("1.0.3"); f2 = QFont("Noto Sans Arabic"); f2.setPixelSize(11); ver.setFont(f2)
        ver.setStyleSheet("color:#8d949b;")
        logo = Glyph("palm", 28, QColor(214, 217, 220))
        head.addWidget(logo)
        head.addWidget(title)
        head.addStretch(1)
        head.addWidget(ver)
        v.addLayout(head)

        self.search = QLineEdit()
        self.search.setPlaceholderText("ابحث عن تطبيق")
        self.search.setAlignment(Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter)
        self.search.setLayoutDirection(Qt.LayoutDirection.RightToLeft)
        self.search.textChanged.connect(self.filter_apps)
        v.addWidget(self.search)

        self.results = QListWidget()
        self.results.setFixedHeight(152)
        self.results.setVerticalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
        self.results.setHorizontalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
        self.results.setStyleSheet("QListWidget::item { min-height: 30px; padding-right: 8px; }")
        self.results.hide()
        v.addWidget(self.results)

        self.rows = QVBoxLayout(); self.rows.setSpacing(2)
        for label, kind in (("كل التطبيقات", "grid"), ("الملفات الحديثة", "clock"), ("الأدوات", "hash")):
            self.rows.addWidget(self._row(label, kind))
        v.addLayout(self.rows)

        sep = QFrame(); sep.setFrameShape(QFrame.Shape.HLine); sep.setStyleSheet("color:#33373c;"); v.addWidget(sep)

        bottom = QHBoxLayout(); bottom.setSpacing(8)
        for label, kind in (("إغلاق النظام", "power"), ("إعادة التشغيل", "restart"), ("قفل", "lock")):
            b = QPushButton(label)
            b.setCursor(Qt.CursorShape.PointingHandCursor)
            b.setStyleSheet("""QPushButton { background:#2a2c30; border:1px solid #3a3e44; border-radius:9px;
                               color:#d8d8d8; padding:8px 6px; } QPushButton:hover { background:#34383d; }""")
            bf = QFont("Noto Sans Arabic"); bf.setPixelSize(11); b.setFont(bf)
            b.setIconSize(QSize(0, 0))
            bottom.addWidget(b)
        v.addLayout(bottom)

        self.setFixedSize(384, 330)
        soft_shadow(body, blur=30, dy=8, alpha=180)

    def _row(self, label, kind):
        w = QWidget(); w.setFixedHeight(34); w.setCursor(Qt.CursorShape.PointingHandCursor)
        h = QHBoxLayout(w); h.setContentsMargins(6, 0, 6, 0); h.setSpacing(10)
        txt = QLabel(label); f = QFont("Noto Sans Arabic"); f.setPixelSize(13); txt.setFont(f)
        ic = Glyph(kind, 18, MUTED)
        chev = QLabel("‹"); chev.setStyleSheet("color:#7f868d;")
        h.addWidget(txt); h.addStretch(1); h.addWidget(ic)
        return w

    def filter_apps(self, text):
        text = text.strip()
        if not text:
            self.results.hide(); self.rows_widget_visible(True); return
        self.rows_widget_visible(False); self.results.show(); self.results.clear()
        for name, kind in APPS:
            if text in name:
                it = QListWidgetItem(name)
                f = QFont("Noto Sans Arabic"); f.setPixelSize(13); it.setFont(f)
                self.results.addItem(it)

    def rows_widget_visible(self, on):
        for i in range(self.rows.count()):
            w = self.rows.itemAt(i).widget()
            if w: w.setVisible(on)

    def paintEvent(self, e):
        if self.pending:
            self.pending = False
            self.panel.note_menu_paint(self)
        super().paintEvent(e)


class QuickSettings(QWidget):
    def __init__(self, panel):
        super().__init__(None, Qt.WindowType.Popup | Qt.WindowType.FramelessWindowHint)
        self.setAttribute(Qt.WidgetAttribute.WA_TranslucentBackground)
        self.setLayoutDirection(Qt.LayoutDirection.RightToLeft)
        body = QWidget(self); body.setObjectName("qs")
        body.setStyleSheet("""
            #qs { background:#1e1f21; border:1px solid #34383d; border-radius:14px; }
            QLabel { color:#e6e6e6; }
            QCheckBox { color:#e6e6e6; spacing:8px; }
            QCheckBox::indicator { width:34px; height:18px; border-radius:9px; background:#3a3e44; border:1px solid #4a4f55; }
            QCheckBox::indicator:checked { background:#a8b0b8; border:1px solid #bcc4cb; }
            QSlider::groove:horizontal { height:4px; background:#3a3e44; border-radius:2px; }
            QSlider::sub-page:horizontal { background:#a8b0b8; border-radius:2px; }
            QSlider::handle:horizontal { width:14px; height:14px; margin:-6px 0; border-radius:7px; background:#e6e6e6; }
        """)
        outer = QVBoxLayout(self); outer.setContentsMargins(0, 0, 0, 0); outer.addWidget(body)
        v = QVBoxLayout(body); v.setContentsMargins(14, 12, 14, 12); v.setSpacing(10)
        t = QLabel("الإعدادات السريعة"); f = QFont("Noto Sans Arabic"); f.setPixelSize(14); f.setWeight(QFont.Weight.DemiBold); t.setFont(f)
        v.addWidget(t)
        self.effects = QCheckBox("المؤثرات")
        self.weak = QCheckBox("وضع الأجهزة الضعيفة")
        self.weak.setChecked(True)
        v.addWidget(self.effects); v.addWidget(self.weak)
        row = QHBoxLayout()
        lab = QLabel("الشفافية"); lab.setFont(f2 := QFont("Noto Sans Arabic")); f2.setPixelSize(12)
        self.slider = QSlider(Qt.Orientation.Horizontal); self.slider.setRange(0, 100); self.slider.setValue(60)
        self.val = QLabel("60%"); self.val.setFont(f2)
        row.addWidget(lab); row.addWidget(self.slider, 1); row.addWidget(self.val)
        self.slider.valueChanged.connect(lambda x: self.val.setText(f"{x}%"))
        v.addLayout(row)
        sep = QFrame(); sep.setFrameShape(QFrame.Shape.HLine); sep.setStyleSheet("color:#33373c;"); v.addWidget(sep)
        vol = QHBoxLayout()
        vi = Glyph("volume", 18, MUTED)
        vol.addWidget(vi)
        s2 = QSlider(Qt.Orientation.Horizontal); s2.setRange(0, 100); s2.setValue(40)
        vol.addWidget(s2, 1)
        v.addLayout(vol)
        self.setFixedSize(330, 292)
        soft_shadow(body, blur=28, dy=6, alpha=170)


class Panel(QWidget):
    def __init__(self):
        super().__init__()
        self.setWindowFlags(Qt.WindowType.FramelessWindowHint | Qt.WindowType.WindowStaysOnBottomHint |
                            Qt.WindowType.BypassWindowManagerHint | Qt.WindowType.Tool)
        self.setAttribute(Qt.WidgetAttribute.WA_TranslucentBackground)
        self.setLayoutDirection(Qt.LayoutDirection.RightToLeft)
        self.first_paint = None
        self.menu = None
        self.quick = None
        self.menu_samples = []
        self.show_ms = []
        self.menu_idle_ms = []
        self.menu_open_pending = None
        self.clock_timer = QTimer(self); self.clock_timer.timeout.connect(self.update); self.clock_timer.start(20000)

    def sizeHint(self): return QSize(1024, 44)

    def paintEvent(self, e):
        p = QPainter(self); p.setRenderHint(QPainter.RenderHint.Antialiasing, True)
        w, h = self.width(), self.height()
        p.setPen(Qt.PenStyle.NoPen); p.setBrush(QBrush(PANEL))
        p.drawRoundedRect(QRectF(0, 0, w, h + 16), 12, 12)
        p.setPen(QPen(QColor(45, 48, 52), 1)); p.drawLine(QPointF(10, 0.5), QPointF(w - 10, 0.5))
        p.setPen(Qt.PenStyle.NoPen)
        # task button (window title) near start button
        f = QFont("Noto Sans Arabic"); f.setPixelSize(12)
        p.setFont(f)
        tw = 250; tx = w - 56 - tw - 8; ty = 6
        p.setBrush(QBrush(TILE)); p.drawRoundedRect(QRectF(tx, ty, tw, h - 12), 9, 9)
        draw_icon(p, "term", QRectF(tx + tw - 26, ty + 6, 15, 15), QColor(210, 213, 216))
        p.setPen(QPen(QColor(226, 226, 226)))
        p.drawText(QRectF(tx + 10, ty, tw - 42, h - 12), int(Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter),
                   "antarlinux@antarlinux — الطرفية")
        # tray icons right of clock side (left area)
        ix = 120
        for k in ("wifi", "volume"):
            draw_icon(p, k, QRectF(ix, 15, 14, 14), QColor(190, 195, 200)); ix += 22
        # clock + date (left end)
        p.setLayoutDirection(Qt.LayoutDirection.LeftToRight)
        p.setPen(QPen(QColor(235, 235, 235)))
        f1 = QFont("Noto Sans Arabic"); f1.setPixelSize(16); p.setFont(f1)
        p.drawText(QRectF(12, 4, 100, 20), int(Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter), self.clock_text())
        f2 = QFont("Noto Sans Arabic"); f2.setPixelSize(10); p.setFont(f2)
        p.setPen(QPen(QColor(150, 156, 162)))
        p.drawText(QRectF(12, 23, 110, 16), int(Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter), self.date_text())
        # start button (palm)
        sx = w - 48
        p.setBrush(QBrush(TILE)); p.drawEllipse(QRectF(sx, 5, 34, 34))
        draw_icon(p, "palm", QRectF(sx + 7, 12, 20, 20), QColor(222, 224, 226))
        p.end()
        if self.first_paint is None:
            self.first_paint = T0.elapsed() / 1000.0
            self.write_metrics()

    def clock_text(self):
        t = time.localtime()
        h = t.tm_hour % 12 or 12
        suffix = "\u0645" if t.tm_hour >= 12 else "\u0635"
        return str(h) + ":" + str(t.tm_min).zfill(2) + " " + suffix

    def date_text(self):
        t = time.localtime()
        days = ["\u0627\u0644\u0627\u062b\u0646\u064a\u0646", "\u0627\u0644\u062b\u0644\u0627\u062b\u0627\u0621", "\u0627\u0644\u0623\u0631\u0628\u0639\u0627\u0621", "\u0627\u0644\u062e\u0645\u064a\u0633", "\u0627\u0644\u062c\u0645\u0639\u0629", "\u0627\u0644\u0633\u0628\u062a", "\u0627\u0644\u0623\u062d\u062f"]
        months = ["\u064a\u0646\u0627\u064a\u0631", "\u0641\u0628\u0631\u0627\u064a\u0631", "\u0645\u0627\u0631\u0633", "\u0623\u0628\u0631\u064a\u0644", "\u0645\u0627\u064a\u0648", "\u064a\u0648\u0646\u064a\u0648", "\u064a\u0648\u0644\u064a\u0648",
                  "\u0623\u063a\u0633\u0637\u0633", "\u0633\u0628\u062a\u0645\u0628\u0631", "\u0623\u0643\u062a\u0648\u0628\u0631", "\u0646\u0648\u0641\u0645\u0628\u0631", "\u062f\u064a\u0633\u0645\u0628\u0631"]
        return f"{days[t.tm_wday]} {t.tm_mday} {months[t.tm_mon - 1]} {t.tm_year}"

    # --- interaction -------------------------------------------------
    def mouseReleaseEvent(self, e):
        w = self.width()
        if e.position().x() >= w - 52 and e.position().y() < 44:
            self.toggle_menu()
        elif e.position().x() <= 118 and e.position().y() < 44:
            self.toggle_quick()

    def toggle_menu(self):
        if self.menu and self.menu.isVisible():
            self.close_menu(); return
        self.open_menu()

    def open_menu(self):
        if self.menu is None:
            self.menu = StartMenu(self)
        self.menu_open_pending = time.perf_counter()
        self.menu.pending = True
        self.menu.move(self.width() - self.menu.width() - 14, self.y() - self.menu.height() - 6)
        t_show = time.perf_counter()
        self.menu.show()
        self.show_ms.append(round((time.perf_counter() - t_show) * 1000.0, 2))
        self.menu.search.setFocus()
        t_trigger = self.menu_open_pending
        QTimer.singleShot(0, lambda: self.note_menu_idle(t_trigger))

    def note_menu_paint(self, m):
        if self.menu_open_pending:
            dt = (time.perf_counter() - self.menu_open_pending) * 1000.0
            self.menu_samples.append(round(dt, 2))
            self.menu_open_pending = None
            self.write_metrics()

    def note_menu_idle(self, t_trigger):
        if t_trigger:
            self.menu_idle_ms.append(round((time.perf_counter() - t_trigger) * 1000.0, 2))
            self.write_metrics()

    def close_menu(self):
        if self.menu: self.menu.hide()

    def toggle_quick(self):
        if self.quick and self.quick.isVisible():
            self.quick.hide(); return
        if self.quick is None:
            self.quick = QuickSettings(self)
        self.quick.move(14, self.y() - self.quick.height() - 6)
        self.quick.show()

    # --- metrics -----------------------------------------------------
    def rss_kb(self):
        tot = 0
        with open("/proc/self/status") as fh:
            for ln in fh:
                if ln.startswith("VmRSS:"):
                    tot = int(ln.split()[1])
        return tot

    def pss_kb(self):
        try:
            with open("/proc/self/smaps_rollup") as fh:
                for ln in fh:
                    if ln.startswith("Pss:"):
                        return int(ln.split()[1])
        except OSError:
            return None
        return None

    def write_metrics(self):
        d = {
            "qt_version": __import__("PyQt6.QtCore", fromlist=["QT_VERSION_STR"]).QT_VERSION_STR,
            "ms_to_first_paint": round(self.first_paint * 1000, 1) if self.first_paint is not None else None,
            "rss_mb": round(self.rss_kb() / 1024, 1),
            "pss_mb": round(self.pss_kb() / 1024, 1) if self.pss_kb() else None,
            "menu_open_ms": self.menu_samples,
            "menu_show_ms": self.show_ms,
            "menu_idle_ms": self.menu_idle_ms,
            "cpu_count": os.cpu_count(),
        }
        os.makedirs(os.path.dirname(OUT), exist_ok=True)
        tmp = OUT + ".tmp"
        with open(tmp, "w") as fh:
            json.dump(d, fh, indent=1, ensure_ascii=False)
        os.replace(tmp, OUT)


def main():
    app = QApplication(sys.argv)
    app.setLayoutDirection(Qt.LayoutDirection.RightToLeft)
    app.setFont(QFont("Noto Sans Arabic", 10))
    sw, sh = 1024, 768
    scr = app.primaryScreen().geometry()
    sw, sh = scr.width(), scr.height()

    bg = QWidget()
    bg.setWindowFlags(Qt.WindowType.FramelessWindowHint | Qt.WindowType.Window)
    bg.setStyleSheet("background: #17181a;")
    bg.setGeometry(0, 0, sw, sh)
    bg.show()

    col = QWidget(bg)
    col.setLayoutDirection(Qt.LayoutDirection.RightToLeft)
    lay = QVBoxLayout(col); lay.setContentsMargins(0, 0, 0, 0); lay.setSpacing(4)
    for label, kind in APPS[:6]:
        lay.addWidget(IconTile(label, kind, col))
    lay.addStretch(1)
    col.setGeometry(sw - 74, 24, 66, sh - 44 - 60)
    col.show()
    for t in col.findChildren(IconTile):
        t.show()

    panel = Panel()
    panel.setGeometry(0, sh - 44, sw, 44)
    panel.show()

    server = QLocalServer()
    try: os.unlink(CTL)
    except OSError: pass
    os.makedirs(os.path.dirname(CTL), exist_ok=True)
    server.listen(CTL)

    def on_conn():
        s = server.nextPendingConnection()
        def handle():
            cmd = bytes(s.readAll()).decode().strip()
            if cmd == "openmenu": panel.open_menu()
            elif cmd == "closemenu": panel.close_menu()
            elif cmd == "openquick": panel.toggle_quick()
            elif cmd == "closequick": panel.toggle_quick()
            elif cmd == "clickmenu": panel.toggle_menu()
            elif cmd.startswith("search:"):
                panel.open_menu()
                QTimer.singleShot(60, lambda t=cmd[7:]: panel.menu.search.setText(t))
            elif cmd == "dump": panel.write_metrics()
            elif cmd == "quit": app.quit()
            elif cmd == "menuopen": s.write(b"1" if panel.menu and panel.menu.isVisible() else b"0"); s.flush(); s.disconnectFromServer(); return
            s.write(b"ok"); s.flush(); s.disconnectFromServer()
        s.readyRead.connect(handle)
    server.newConnection.connect(on_conn)

    QTimer.singleShot(50, panel.write_metrics)
    sys.exit(app.exec())


if __name__ == "__main__":
    main()
