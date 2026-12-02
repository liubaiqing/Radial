#pragma once
static constexpr char workspaceStyle[] = R"QSS(
QWidget {font-family:"Segoe UI","Microsoft YaHei UI";font-size:13px;color:#302F37}
QMainWindow,QMenuBar,QToolBar,QDockWidget,QWidget#catalog {background:#F6F5F3}
QMenuBar::item:selected,QMenu::item:selected {background:#e1ebfc}
QToolBar {spacing:4px;padding:8px;border:0;border-bottom:1px solid #d8dee7}
QToolBar::separator {background:#cdd5df;width:1px;margin:6px 7px}
QToolButton {padding:6px 10px;border:1px solid transparent;border-radius:5px}
QToolButton:hover,QPushButton:hover {background:#EDE7F5}
QToolButton:pressed {background:#ccdafa}
QToolButton#primary {background:#6343A2;color:white;font-weight:600}
QToolButton#primary:hover {background:#47317C}
QToolButton:disabled {color:#939dac}
QLabel#brand {font-size:17px;font-weight:700;color:#362D43;padding:0 16px 0 5px}
QLabel#heading {font-size:17px;font-weight:600;padding:4px 0}
QLineEdit,QPlainTextEdit {background:white;border:1px solid #cbd4df;border-radius:5px;padding:6px}
QLineEdit:focus,QPlainTextEdit:focus {border:1px solid #7754AE}
QListWidget {background:transparent;border:0;outline:0}
QListWidget::item {background:white;border:1px solid #DDDAD8;border-radius:7px;color:#23364a}
QListWidget::item:hover {background:#F4F0F8;border-color:#B5A3C9}
QListWidget::item:selected {background:#EEE9F5;border-color:#7958AA;color:#473160}
QGraphicsView {background:white;border:1px solid #DDDAD8}
QToolTip {background:#253447;color:white;padding:5px;border:0}
QScrollBar:vertical {background:transparent;width:8px}
QScrollBar::handle:vertical {background:#c6cfdc;border-radius:4px;min-height:24px}
QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0}
)QSS";
