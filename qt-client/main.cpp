#include "mainwindow.h"

#include <QApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setStyleSheet(R"QSS(
QWidget {
    background-color: #FFFFFF;
    color: #1F2937;
}
QMainWindow, QDialog, QMessageBox {
    background-color: #FFFFFF;
}
QLabel {
    background-color: transparent;
    color: #1F2937;
}
QLabel#titleLabel {
    color: #1E3A5F;
}
QLabel#hintLabel {
    color: #64748B;
}
QLabel#brandTitle {
    color: #1E3A5F;
}
QLabel#roleBadge {
    color: #1F5C4D;
    background-color: #E8F4EF;
    border-radius: 11px;
}
QLabel#welcomeLabel {
    color: #64748B;
}
QPushButton#secondaryButton {
    background-color: #FFFFFF;
    color: #1E3A5F;
    border: 1px solid #1E3A5F;
}
QPushButton#secondaryButton:hover {
    background-color: #E8F0F8;
    border-color: #1E3A5F;
    color: #1E3A5F;
}
QPushButton#secondaryButton:pressed {
    background-color: #DCEBFA;
    border-color: #1E3A5F;
    color: #1E3A5F;
}
QFrame#navHero {
    background-color: #FFFFFF;
    border: none;
    border-image: url(:/assets/booknest_nav_banner.png);
}
QTabBar#navTabs {
    background-color: transparent;
}
QFrame#pageCard {
    background-color: #FFFFFF;
    border: 1px solid #D9E2EC;
    border-radius: 8px;
}
QStackedWidget#pageStack {
    background-color: transparent;
    border: none;
}
QDialogButtonBox {
    background-color: transparent;
    border: none;
}
QFrame#dialogHeader {
    background-color: #F8FAFC;
    border: none;
    border-bottom: 1px solid #E2E8F0;
}
QFrame#dialogFooter {
    background-color: #F8FAFC;
    border: none;
    border-top: 1px solid #E2E8F0;
}
QLabel#dialogTitle {
    color: #1B2A41;
    font-size: 19px;
    font-weight: 700;
}
QLabel#dialogSubtitle {
    color: #64748B;
    font-size: 13px;
}
QLabel#dialogInfo {
    color: #475569;
    font-size: 13px;
}
QGroupBox#dialogGroup {
    background-color: #FBFCFE;
    border: 1px solid #DCE5EF;
    border-radius: 8px;
    margin-top: 16px;
    padding-top: 12px;
}
QGroupBox#dialogGroup::title {
    subcontrol-origin: margin;
    left: 12px;
    padding: 0 6px;
    color: #1F5C4D;
    font-weight: bold;
    background-color: #FBFCFE;
}
QLabel#detailBookTitle {
    color: #1B2A41;
    font-size: 24px;
    font-weight: 700;
}
QToolTip {
    background-color: #FFFFFF;
    color: #1F2937;
    border: 1px solid #D9E2EC;
    padding: 4px 8px;
}
QLineEdit, QTextEdit, QPlainTextEdit, QComboBox {
    background-color: #FFFFFF;
    color: #1F2937;
    border: 1px solid #CBD5E1;
    border-radius: 6px;
    padding: 6px 10px;
    min-height: 22px;
    selection-background-color: #DCEBFA;
    selection-color: #1F2937;
}
QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus, QComboBox:focus {
    border: 1px solid #1E3A5F;
}
QLineEdit:disabled, QTextEdit:disabled, QPlainTextEdit:disabled, QComboBox:disabled {
    background-color: #F1F5F9;
    color: #94A3B8;
    border-color: #E2E8F0;
}
QComboBox QAbstractItemView {
    background-color: #FFFFFF;
    color: #1F2937;
    border: 1px solid #D9E2EC;
    selection-background-color: #E8F0F8;
    selection-color: #1F2937;
}
QPushButton {
    background-color: #1E3A5F;
    color: #FFFFFF;
    border: 1px solid #1E3A5F;
    border-radius: 6px;
    padding: 7px 16px;
    min-height: 22px;
}
QPushButton:hover {
    background-color: #2B4E7A;
    border-color: #2B4E7A;
}
QPushButton:pressed {
    background-color: #152B47;
    border-color: #152B47;
}
QPushButton:disabled {
    background-color: #E2E8F0;
    color: #94A3B8;
    border-color: #CBD5E1;
}
QTableWidget QPushButton, QTableView QPushButton {
    background-color: #FFFFFF;
    color: #1F5C4D;
    border: 1px solid #1F5C4D;
    border-radius: 4px;
    padding: 4px 12px;
    min-height: 18px;
}
QTableWidget QPushButton:hover, QTableView QPushButton:hover {
    background-color: #E8F4EF;
    border-color: #2A705D;
    color: #164538;
}
QTableWidget QPushButton:pressed, QTableView QPushButton:pressed {
    background-color: #D3EADF;
}
QTableWidget QPushButton:disabled, QTableView QPushButton:disabled {
    background-color: #F8FAFC;
    color: #94A3B8;
    border-color: #CBD5E1;
}
QCheckBox, QRadioButton {
    color: #1F2937;
    spacing: 6px;
}
QGroupBox {
    background-color: #FFFFFF;
    border: 1px solid #D9E2EC;
    border-radius: 8px;
    margin-top: 14px;
    padding-top: 10px;
}
QGroupBox::title {
    subcontrol-origin: margin;
    left: 12px;
    padding: 0 6px;
    color: #1F5C4D;
    font-weight: bold;
}
QTabWidget::pane {
    background-color: #FFFFFF;
    border: 1px solid #D9E2EC;
    border-radius: 8px;
}
QTabBar::tab {
    background-color: #F8FAFC;
    color: #1F5C4D;
    border: 1px solid #D9E2EC;
    border-bottom: none;
    border-top-left-radius: 6px;
    border-top-right-radius: 6px;
    padding: 8px 18px;
    margin-right: 4px;
    min-width: 72px;
}
QTabBar::tab:selected {
    background-color: #1E3A5F;
    color: #FFFFFF;
    font-weight: bold;
    border-color: #1E3A5F;
}
QTabBar::tab:hover:!selected {
    background-color: #E8F4EF;
    color: #164538;
}
QTableWidget, QTableView, QListWidget, QTreeWidget {
    background-color: #FFFFFF;
    alternate-background-color: #FAFCFE;
    color: #1F2937;
    gridline-color: #E2E8F0;
    border: 1px solid #D9E2EC;
    border-radius: 6px;
    selection-background-color: #DCEBFA;
    selection-color: #1F2937;
}
QHeaderView {
    background-color: #F1F5F9;
}
QHeaderView::section {
    background-color: #F1F5F9;
    color: #1F2937;
    border: none;
    border-bottom: 1px solid #D9E2EC;
    border-right: 1px solid #E2E8F0;
    padding: 8px 6px;
    font-weight: bold;
}
QTableCornerButton::section {
    background-color: #F1F5F9;
    border: none;
    border-bottom: 1px solid #D9E2EC;
}
QScrollBar:vertical {
    background: #FFFFFF;
    width: 12px;
    margin: 0;
}
QScrollBar::handle:vertical {
    background: #CBD5E1;
    border-radius: 6px;
    min-height: 24px;
}
QScrollBar::handle:vertical:hover {
    background: #94A3B8;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0;
}
QScrollBar:horizontal {
    background: #FFFFFF;
    height: 12px;
    margin: 0;
}
QScrollBar::handle:horizontal {
    background: #CBD5E1;
    border-radius: 6px;
    min-width: 24px;
}
QScrollBar::handle:horizontal:hover {
    background: #94A3B8;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    width: 0;
}
QMessageBox QLabel {
    color: #1F2937;
}
QMessageBox QPushButton {
    min-width: 80px;
}
)QSS");

    QTranslator qtTranslator;
    const QString translationPath =
        QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    if (qtTranslator.load(QLocale(QLocale::Chinese, QLocale::China),
                          QStringLiteral("qtbase"), QStringLiteral("_"),
                          translationPath)) {
        a.installTranslator(&qtTranslator);
    }

    MainWindow w;
    w.show();
    return QApplication::exec();
}
