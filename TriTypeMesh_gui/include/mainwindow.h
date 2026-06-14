#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTreeWidget>
#include <QTextEdit>
#include <QSplitter>
#include <QComboBox>
#include <QSlider>
#include <QLabel>
#include <QSpinBox>
#include <QCheckBox>
#include <QGroupBox>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTabWidget>

#include "fontmanager.h"
#include "glwidget.h"

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onOpenFont();
    void onGlyphSelected(int glyphIndex);
    void onCharSelected();
    void onCharInput();
    void onQualityChanged(int value);
    void onDepthChanged(double value);
    void onViewModeChanged(int index);
    void onExportObj();
    void onExportSvg();
    void onAbout();
    void onSearchChar();

private:
    void setupUI();
    void buildFontInfoTab();
    void buildGlyphViewTab();
    void buildCharMapTab();
    void buildExportTab();
    void updateFontInfo();
    void populateCharGrid();
    void refreshGlyphView();
    void setStatus(const QString &msg);

    FontManager *m_fontMgr;
    GLWidget *m_glWidget;

    // UI Components
    QTabWidget *m_tabs;

    // Font Info tab
    QTreeWidget *m_infoTree;

    // Glyph View tab
    QComboBox *m_glyphCombo;
    QComboBox *m_viewModeCombo;
    QSlider *m_qualitySlider;
    QLabel *m_qualityLabel;
    QDoubleSpinBox *m_depthSpin;
    QCheckBox *m_wireframeCheck;
    QCheckBox *m_verticesCheck;
    QLabel *m_glyphInfoLabel;
    QLineEdit *m_charInput;

    // Char Map tab
    QTableWidget *m_charTable;
    QLineEdit *m_charSearchEdit;
    QPushButton *m_charSearchBtn;

    // Export tab
    QPushButton *m_exportObjBtn;
    QPushButton *m_exportSvgBtn;
    QSpinBox *m_exportQualitySpin;
    QCheckBox *m_export3dCheck;
    QLabel *m_exportStatusLabel;

    // Status
    QLabel *m_statusLabel;
};

#endif // MAINWINDOW_H
