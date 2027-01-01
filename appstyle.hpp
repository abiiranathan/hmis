#ifndef APPSTYLE_HPP
#define APPSTYLE_HPP

#include <QString>

inline QString applicationStyleSheet() {
    return QStringLiteral(R"QSS(
/* Base surfaces and typography */
QWidget {
    color: #1e293b;
    selection-background-color: #0f766e;
    selection-color: #ffffff;
}
QMainWindow, QDialog {
    background-color: #eef3f7;
}
QToolTip {
    background-color: #0f172a;
    color: #f8fafc;
    border: 1px solid #334155;
    border-radius: 4px;
    padding: 4px 7px;
}
QLabel {
    background-color: transparent;
}
QLabel#registerLabel {
    font-size: 20px;
    font-weight: 700;
    color: #0f766e;
}

/* Menu and toolbar */
QMenuBar {
    background-color: #ffffff;
    color: #1e293b;
    border-bottom: 1px solid #d6e0e8;
    padding: 2px 4px;
}
QMenuBar::item {
    background-color: transparent;
    padding: 5px 10px;
    border-radius: 4px;
}
QMenuBar::item:selected {
    background-color: #e2e8f0;
}
QMenu {
    background-color: #ffffff;
    color: #1e293b;
    border: 1px solid #cbd5e1;
    border-radius: 6px;
    padding: 5px;
}
QMenu::item {
    padding: 6px 24px 6px 10px;
    border-radius: 4px;
}
QMenu::item:selected {
    background-color: #ccfbf1;
    color: #115e59;
}
QMenu::separator {
    height: 1px;
    background-color: #e2e8f0;
    margin: 4px 6px;
}
QToolBar {
    background-color: #ffffff;
    border: none;
    border-bottom: 1px solid #d6e0e8;
    spacing: 4px;
    padding: 4px 8px;
}
QToolBar QToolButton {
    color: #334155;
    background-color: transparent;
    border: 1px solid transparent;
    border-radius: 5px;
    padding: 4px 9px;
    font-weight: 600;
}
QToolBar QToolButton:hover {
    color: #0f766e;
    background-color: #e6f4f1;
    border-color: #99f6e4;
}
QToolBar QToolButton:pressed {
    background-color: #ccfbf1;
}
QToolBar::separator {
    width: 1px;
    background-color: #d6e0e8;
    margin: 4px 6px;
}

/* Tabs */
QTabWidget::pane {
    background-color: #f8fafc;
    border: 1px solid #d6e0e8;
    border-radius: 8px;
    top: -1px;
    padding: 4px;
}
QTabBar {
    background-color: transparent;
    qproperty-drawBase: 0;
}
QTabBar::tab {
    background-color: #e6eef4;
    color: #475569;
    border: 1px solid #d6e0e8;
    border-bottom: none;
    border-top-left-radius: 7px;
    border-top-right-radius: 7px;
    padding: 7px 16px;
    margin-right: 3px;
    font-weight: 600;
}
QTabBar::tab:hover {
    background-color: #dbe8f0;
    color: #0f766e;
}
QTabBar::tab:selected {
    background-color: #ffffff;
    color: #0f766e;
    border-bottom: 2px solid #0f766e;
}

/* Buttons */
QPushButton {
    background-color: #ffffff;
    color: #1e293b;
    border: 1px solid #cbd5e1;
    border-radius: 6px;
    padding: 6px 14px;
    min-height: 18px;
    font-weight: 600;
}
QPushButton:hover {
    background-color: #f1f5f9;
    border-color: #94a3b8;
}
QPushButton:pressed {
    background-color: #e2e8f0;
}
QPushButton:focus {
    border: 1px solid #0f766e;
}
QPushButton:disabled {
    background-color: #f1f5f9;
    color: #94a3b8;
    border-color: #e2e8f0;
}
QPushButton#primaryButton, QPushButton#btnSave, QPushButton#btnSaveReferral {
    background-color: #0f766e;
    color: #ffffff;
    border: 1px solid #0f766e;
}
QPushButton#primaryButton:hover, QPushButton#btnSave:hover,
QPushButton#btnSaveReferral:hover {
    background-color: #115e59;
    border-color: #115e59;
}
QPushButton#primaryButton:pressed, QPushButton#btnSave:pressed,
QPushButton#btnSaveReferral:pressed {
    background-color: #134e4a;
    border-color: #134e4a;
}
QPushButton#btnSave, QPushButton#btnReset {
    padding: 2px 10px;
    min-height: 14px;
    font-size: 11px;
}
QPushButton#btnDelete {
    color: #b91c1c;
    border-color: #fecaca;
    background-color: #ffffff;
}
QPushButton#btnDelete:hover {
    background-color: #fef2f2;
    border-color: #f87171;
}
QPushButton#btnPrevMonth, QPushButton#btnNextMonth {
    padding: 2px 0px;
    min-height: 18px;
}
QToolButton {
    background-color: #ffffff;
    color: #334155;
    border: 1px solid #cbd5e1;
    border-radius: 6px;
    padding: 4px 7px;
}
QToolButton:hover {
    background-color: #f1f5f9;
    border-color: #94a3b8;
}
QToolButton:pressed {
    background-color: #e2e8f0;
}

/* Inputs */
QLineEdit, QSpinBox, QDoubleSpinBox, QDateEdit, QTimeEdit, QDateTimeEdit {
    background-color: #ffffff;
    color: #1e293b;
    border: 1px solid #cbd5e1;
    border-radius: 6px;
    padding: 5px 8px;
    min-height: 18px;
    selection-background-color: #0f766e;
    selection-color: #ffffff;
}
QLineEdit:hover, QSpinBox:hover, QDoubleSpinBox:hover, QDateEdit:hover,
QTimeEdit:hover, QDateTimeEdit:hover {
    border-color: #94a3b8;
}
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QDateEdit:focus,
QTimeEdit:focus, QDateTimeEdit:focus {
    border: 1px solid #0f766e;
}
QLineEdit:disabled, QSpinBox:disabled, QDoubleSpinBox:disabled, QDateEdit:disabled {
    background-color: #f1f5f9;
    color: #94a3b8;
    border-color: #e2e8f0;
}
QComboBox {
    background-color: #ffffff;
    color: #1e293b;
    border: 1px solid #cbd5e1;
    border-radius: 6px;
    padding: 4px 8px;
    min-height: 20px;
}
QComboBox:hover {
    border-color: #94a3b8;
}
QComboBox:focus {
    border: 1px solid #0f766e;
}
QComboBox:disabled {
    background-color: #f1f5f9;
    color: #94a3b8;
}
QComboBox QAbstractItemView {
    background-color: #ffffff;
    color: #1e293b;
    border: 1px solid #cbd5e1;
    border-radius: 6px;
    padding: 4px;
    outline: 0;
    selection-background-color: #ccfbf1;
    selection-color: #115e59;
}
QCheckBox {
    spacing: 6px;
    color: #334155;
}
QCheckBox:disabled {
    color: #94a3b8;
}

/* Sidebar cards */
QFrame#frame {
    background-color: transparent;
    border: none;
}
QFrame#sidebar {
    background-color: #ffffff;
    border: 1px solid #d6e0e8;
    border-radius: 8px;
}
QFrame#referralFrame {
    background-color: #f8fafc;
    border: 1px solid #d6e0e8;
    border-radius: 8px;
}
QGroupBox {
    background-color: #ffffff;
    border: 1px solid #d6e0e8;
    border-radius: 8px;
    margin-top: 10px;
    padding-top: 6px;
    font-weight: 600;
    color: #115e59;
}
QGroupBox::title {
    subcontrol-origin: margin;
    subcontrol-position: top left;
    left: 10px;
    padding: 0 4px;
    color: #0f766e;
    background-color: transparent;
}

/* Lists, tables and text areas */
QListWidget, QTableWidget, QTreeWidget, QTreeView, QListView {
    background-color: #ffffff;
    alternate-background-color: #f8fafc;
    color: #1e293b;
    border: 1px solid #d6e0e8;
    border-radius: 8px;
    outline: 0;
}
QListWidget::item, QListView::item {
    padding: 3px 6px;
    border-radius: 4px;
}
QListWidget::item:hover, QListView::item:hover {
    background-color: #f1f5f9;
}
QListWidget::item:selected, QListView::item:selected {
    background-color: #ccfbf1;
    color: #115e59;
}
QTableWidget {
    gridline-color: #e2e8f0;
    selection-background-color: #ccfbf1;
    selection-color: #115e59;
}
QTableWidget::item, QTableView::item {
    padding: 2px 5px;
}
QTableWidget::item:selected, QTableView::item:selected {
    background-color: #ccfbf1;
    color: #115e59;
}
QHeaderView {
    background-color: transparent;
}
QHeaderView::section {
    background-color: #e6eef4;
    color: #334155;
    border: none;
    border-right: 1px solid #d6e0e8;
    border-bottom: 1px solid #d6e0e8;
    padding: 4px 6px;
    font-weight: 600;
}
QHeaderView::section:hover {
    background-color: #d7e7f1;
}
QTableCornerButton::section {
    background-color: #e6eef4;
    border: none;
    border-right: 1px solid #d6e0e8;
    border-bottom: 1px solid #d6e0e8;
}
QPlainTextEdit, QTextEdit, QTextBrowser {
    background-color: #ffffff;
    color: #1e293b;
    border: 1px solid #d6e0e8;
    border-radius: 8px;
    padding: 5px;
    selection-background-color: #0f766e;
    selection-color: #ffffff;
}
QPlainTextEdit:focus, QTextEdit:focus, QTextBrowser:focus {
    border: 1px solid #0f766e;
}
QScrollArea {
    background-color: transparent;
    border: none;
}

/* Scrollbars */
QScrollBar:vertical {
    background-color: transparent;
    width: 10px;
    margin: 2px;
}
QScrollBar::handle:vertical {
    background-color: #cbd5e1;
    min-height: 28px;
    border-radius: 4px;
}
QScrollBar::handle:vertical:hover {
    background-color: #94a3b8;
}
QScrollBar:horizontal {
    background-color: transparent;
    height: 10px;
    margin: 2px;
}
QScrollBar::handle:horizontal {
    background-color: #cbd5e1;
    min-width: 28px;
    border-radius: 4px;
}
QScrollBar::handle:horizontal:hover {
    background-color: #94a3b8;
}
QScrollBar::add-line, QScrollBar::sub-line {
    width: 0px;
    height: 0px;
}
QScrollBar::add-page, QScrollBar::sub-page {
    background-color: transparent;
}

/* Splitter and status bar */
QSplitter::handle {
    background-color: #cbd5e1;
}
QSplitter::handle:hover {
    background-color: #0f766e;
}
QStatusBar {
    background-color: #ffffff;
    color: #475569;
    border-top: 1px solid #d6e0e8;
}
)QSS");
}

#endif  // APPSTYLE_HPP
