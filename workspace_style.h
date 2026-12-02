#pragma once
static constexpr char workspaceStyle[] = R"QSS(
QWidget {font-family:"Segoe UI","Microsoft YaHei UI";font-size:13px;color:#243445}
QMainWindow,QMenuBar,QToolBar,QDockWidget,QWidget#catalog {background:#f4f6f9}
QMenuBar::item:selected,QMenu::item:selected {background:#e1ebfc}
QToolBar {spacing:4px;padding:8px;border:0;border-bottom:1px solid #d8dee7}
QToolBar::separator {background:#cdd5df;width:1px;margin:6px 7px}
QToolButton {padding:6px 10px;border:1px solid transparent;border-radius:5px}
QToolButton:hover,QPushButton:hover {background:#e2eafb}
QToolButton:pressed {background:#ccdafa}
QToolButton#primary {background:#285acd;color:white;font-weight:600}
QToolButton#primary:hover {background:#194bb9}
QToolButton:disabled {color:#939dac}
QLabel#brand {font-size:17px;font-weight:700;color:#1d3554;padding:0 16px 0 5px}
QLabel#heading {font-size:17px;font-weight:600;padding:4px 0}
QLineEdit,QPlainTextEdit {background:white;border:1px solid #cbd4df;border-radius:5px;padding:6px}
QLineEdit:focus,QPlainTextEdit:focus {border:1px solid #3568d6}
QListWidget {background:transparent;border:0;outline:0}
QListWidget::item {background:white;border:1px solid #d9dfe7;border-radius:7px;color:#23364a}
QListWidget::item:hover {background:#f2f6ff;border-color:#9db6e4}
QListWidget::item:selected {background:#e6efff;border-color:#4675cf;color:#184789}
QGraphicsView {background:white;border:1px solid #d9dfe7}
QToolTip {background:#253447;color:white;padding:5px;border:0}
QScrollBar:vertical {background:transparent;width:8px}
QScrollBar::handle:vertical {background:#c6cfdc;border-radius:4px;min-height:24px}
QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0}
)QSS";
