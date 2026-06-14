#include "mainwindow.h"

#include <QApplication>
#include <QMenuBar>
#include "exportobj.h"
#include <QMenu>
#include <QAction>
#include <QFileDialog>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QScrollArea>
#include <QFile>
#include <QTextStream>
#include <QToolBar>
#include <QStatusBar>
#include <QTimer>
#include <QtMath>
#include <cstdio>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_fontMgr(new FontManager())
{
    setupUI();
    setWindowTitle("TriTypeMesh GUI - TrueType Font to Mesh Tool");
    resize(1200, 800);
    setStatus("Ready - Open a TTF font file to begin");
}

MainWindow::~MainWindow()
{
    delete m_fontMgr;
}

void MainWindow::setupUI()
{
    // Menu
    QMenuBar *mb = menuBar();

    QMenu *fileMenu = mb->addMenu("&File");
    QAction *openAct = fileMenu->addAction("&Open Font...");
    openAct->setShortcut(QKeySequence("Ctrl+O"));
    connect(openAct, &QAction::triggered, this, &MainWindow::onOpenFont);

    QAction *closeAct = fileMenu->addAction("&Close Font");
    closeAct->setShortcut(QKeySequence("Ctrl+W"));
    connect(closeAct, &QAction::triggered, [this]() {
        m_fontMgr->unloadFont();
        updateFontInfo();
        m_glyphCombo->clear();
        m_charTable->setRowCount(0);
        setStatus("Font closed");
    });

    fileMenu->addSeparator();

    QAction *exitAct = fileMenu->addAction("E&xit");
    exitAct->setShortcut(QKeySequence("Ctrl+Q"));
    connect(exitAct, &QAction::triggered, this, &QWidget::close);

    QMenu *exportMenu = mb->addMenu("&Export");
    QAction *expObjAct = exportMenu->addAction("Export &OBJ...");
    connect(expObjAct, &QAction::triggered, this, &MainWindow::onExportObj);
    QAction *expSvgAct = exportMenu->addAction("Export S&VG Path...");
    connect(expSvgAct, &QAction::triggered, this, &MainWindow::onExportSvg);

    QMenu *helpMenu = mb->addMenu("&Help");
    QAction *aboutAct = helpMenu->addAction("&About...");
    connect(aboutAct, &QAction::triggered, this, &MainWindow::onAbout);

    // Toolbar
    QToolBar *toolbar = addToolBar("Main Toolbar");
    toolbar->setMovable(false);
    QAction *openTool = toolbar->addAction("Open Font");
    connect(openTool, &QAction::triggered, this, &MainWindow::onOpenFont);

    // Central widget
    QWidget *central = new QWidget(this);
    QHBoxLayout *mainLayout = new QHBoxLayout(central);
    mainLayout->setContentsMargins(4, 4, 4, 4);

    // Left panel - tabs
    m_tabs = new QTabWidget(this);
    m_tabs->setMinimumWidth(360);
    m_tabs->setMaximumWidth(450);

    // GL widget must be created before tab-building functions
    // because buildGlyphViewTab() connects signals to it
    m_glWidget = new GLWidget(this);

    buildFontInfoTab();
    buildGlyphViewTab();
    buildCharMapTab();
    buildExportTab();

    // Splitter
    QSplitter *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->addWidget(m_tabs);
    splitter->addWidget(m_glWidget);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({400, 800});

    mainLayout->addWidget(splitter);
    setCentralWidget(central);

    // Status bar
    m_statusLabel = new QLabel(this);
    statusBar()->addPermanentWidget(m_statusLabel, 1);
}

void MainWindow::buildFontInfoTab()
{
    QWidget *tab = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(tab);

    m_infoTree = new QTreeWidget(this);
    m_infoTree->setHeaderLabels({"Property", "Value"});
    m_infoTree->setAlternatingRowColors(true);
    m_infoTree->setRootIsDecorated(false);
    m_infoTree->header()->setStretchLastSection(true);
    m_infoTree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    layout->addWidget(m_infoTree);

    m_tabs->addTab(tab, "Font Info");
}

void MainWindow::buildGlyphViewTab()
{
    QWidget *tab = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(tab);
    layout->setSpacing(8);

    // Glyph selection
    QGroupBox *selGroup = new QGroupBox("Glyph Selection", this);
    QVBoxLayout *selLayout = new QVBoxLayout(selGroup);

    m_glyphCombo = new QComboBox(this);
    m_glyphCombo->setEditable(true);
    m_glyphCombo->setInsertPolicy(QComboBox::NoInsert);
    connect(m_glyphCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onGlyphSelected);
    selLayout->addWidget(new QLabel("Glyph Index:"));
    selLayout->addWidget(m_glyphCombo);

    layout->addWidget(selGroup);

    // Character input
    QGroupBox *charGroup = new QGroupBox("Input Character", this);
    QHBoxLayout *charLayout = new QHBoxLayout(charGroup);
    m_charInput = new QLineEdit(this);
    m_charInput->setPlaceholderText("Enter a character (e.g. A, 0x6211)");
    m_charInput->setMaxLength(4);
    QPushButton *charBtn = new QPushButton("Show", this);
    charLayout->addWidget(m_charInput);
    charLayout->addWidget(charBtn);
    layout->addWidget(charGroup);
    connect(charBtn, &QPushButton::clicked, this, &MainWindow::onCharInput);
    connect(m_charInput, &QLineEdit::returnPressed, this, &MainWindow::onCharInput);

    // View controls
    QGroupBox *viewGroup = new QGroupBox("View Controls", this);
    QVBoxLayout *viewLayout = new QVBoxLayout(viewGroup);

    m_viewModeCombo = new QComboBox(this);
    m_viewModeCombo->addItem("2D View (Filled)");
    m_viewModeCombo->addItem("2D View (Wireframe)");
    m_viewModeCombo->addItem("Outline Mode");
    m_viewModeCombo->addItem("3D View");
    viewLayout->addWidget(new QLabel("View Mode:"));
    viewLayout->addWidget(m_viewModeCombo);
    connect(m_viewModeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onViewModeChanged);

    // Quality
    QHBoxLayout *qualLayout = new QHBoxLayout();
    qualLayout->addWidget(new QLabel("Quality:"));
    m_qualitySlider = new QSlider(Qt::Horizontal, this);
    m_qualitySlider->setRange(8, 128);
    m_qualitySlider->setValue(50);
    m_qualityLabel = new QLabel("50", this);
    m_qualityLabel->setMinimumWidth(30);
    qualLayout->addWidget(m_qualitySlider);
    qualLayout->addWidget(m_qualityLabel);
    viewLayout->addLayout(qualLayout);
    connect(m_qualitySlider, &QSlider::valueChanged, this, &MainWindow::onQualityChanged);

    // Depth
    QHBoxLayout *depthLayout = new QHBoxLayout();
    depthLayout->addWidget(new QLabel("3D Depth:"));
    m_depthSpin = new QDoubleSpinBox(this);
    m_depthSpin->setRange(0.02, 3.0);
    m_depthSpin->setSingleStep(0.05);
    m_depthSpin->setValue(0.3);
    depthLayout->addWidget(m_depthSpin);
    viewLayout->addLayout(depthLayout);
    connect(m_depthSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, &MainWindow::onDepthChanged);

    // Options
    m_wireframeCheck = new QCheckBox("Show Wireframe", this);
    m_wireframeCheck->setChecked(true);
    viewLayout->addWidget(m_wireframeCheck);
    connect(m_wireframeCheck, &QCheckBox::toggled, m_glWidget, &GLWidget::setShowWireframe);

    m_verticesCheck = new QCheckBox("Fill Triangles", this);
    m_verticesCheck->setChecked(true);
    viewLayout->addWidget(m_verticesCheck);
    connect(m_verticesCheck, &QCheckBox::toggled, m_glWidget, &GLWidget::setShowVertices);

    layout->addWidget(viewGroup);

    // Glyph info
    m_glyphInfoLabel = new QLabel(this);
    m_glyphInfoLabel->setWordWrap(true);
    m_glyphInfoLabel->setStyleSheet("background: #f0f0f0; color: #000000; padding: 6px; border-radius: 4px;");
    m_glyphInfoLabel->setText("No glyph selected");
    layout->addWidget(m_glyphInfoLabel);

    layout->addStretch();

    m_tabs->addTab(tab, "Glyph View");
}

void MainWindow::buildCharMapTab()
{
    QWidget *tab = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(tab);

    // Search
    QHBoxLayout *searchLayout = new QHBoxLayout();
    m_charSearchEdit = new QLineEdit(this);
    m_charSearchEdit->setPlaceholderText("Search character (enter char or Unicode, e.g. 0x41)");
    m_charSearchBtn = new QPushButton("Search", this);
    searchLayout->addWidget(m_charSearchEdit);
    searchLayout->addWidget(m_charSearchBtn);
    layout->addLayout(searchLayout);
    connect(m_charSearchBtn, &QPushButton::clicked, this, &MainWindow::onSearchChar);
    connect(m_charSearchEdit, &QLineEdit::returnPressed, this, &MainWindow::onSearchChar);

    // Table
    m_charTable = new QTableWidget(this);
    m_charTable->setColumnCount(3);
    m_charTable->setHorizontalHeaderLabels({"Char", "Code", "Glyph Index"});
    m_charTable->horizontalHeader()->setStretchLastSection(true);
    m_charTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_charTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_charTable->verticalHeader()->setVisible(false);
    connect(m_charTable, &QTableWidget::cellClicked, [this](int row, int) {
        QTableWidgetItem *item = m_charTable->item(row, 2);
        if (item) {
            int glyphIdx = item->text().toInt();
            onGlyphSelected(glyphIdx);
            m_tabs->setCurrentIndex(1); // Switch to glyph view tab
        }
    });
    layout->addWidget(m_charTable);

    m_tabs->addTab(tab, "Char Map");
}

void MainWindow::buildExportTab()
{
    QWidget *tab = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(tab);

    QGroupBox *exportGroup = new QGroupBox("Export Settings", this);
    QVBoxLayout *expLayout = new QVBoxLayout(exportGroup);

    QHBoxLayout *qLayout = new QHBoxLayout();
    qLayout->addWidget(new QLabel("Export Quality:"));
    m_exportQualitySpin = new QSpinBox(this);
    m_exportQualitySpin->setRange(8, 128);
    m_exportQualitySpin->setValue(50);
    qLayout->addWidget(m_exportQualitySpin);
    qLayout->addStretch();
    expLayout->addLayout(qLayout);

    m_export3dCheck = new QCheckBox("Export as 3D mesh (with depth extrusion)", this);
    m_export3dCheck->setChecked(false);
    expLayout->addWidget(m_export3dCheck);

    m_exportObjBtn = new QPushButton("Export Wavefront OBJ...", this);
    m_exportObjBtn->setMinimumHeight(36);
    connect(m_exportObjBtn, &QPushButton::clicked, this, &MainWindow::onExportObj);
    expLayout->addWidget(m_exportObjBtn);

    m_exportSvgBtn = new QPushButton("Export Current Glyph as SVG Path...", this);
    m_exportSvgBtn->setMinimumHeight(36);
    connect(m_exportSvgBtn, &QPushButton::clicked, this, &MainWindow::onExportSvg);
    expLayout->addWidget(m_exportSvgBtn);

    m_exportStatusLabel = new QLabel("", this);
    m_exportStatusLabel->setWordWrap(true);
    expLayout->addWidget(m_exportStatusLabel);

    layout->addWidget(exportGroup);

    // Info
    QGroupBox *infoGroup = new QGroupBox("Shortcuts", this);
    QVBoxLayout *infoLayout = new QVBoxLayout(infoGroup);
    infoLayout->addWidget(new QLabel("• Mouse wheel: Zoom in/out"));
    infoLayout->addWidget(new QLabel("• Mouse drag: Pan view"));
    infoLayout->addWidget(new QLabel("• Ctrl+O: Open font"));
    infoLayout->addWidget(new QLabel("• Double-click char map: Jump to glyph"));
    layout->addWidget(infoGroup);

    layout->addStretch();
    m_tabs->addTab(tab, "Export");

    // Initial state
    m_exportObjBtn->setEnabled(false);
    m_exportSvgBtn->setEnabled(false);
}

void MainWindow::onOpenFont()
{
    QString filePath = QFileDialog::getOpenFileName(
        this, "Select TrueType Font File", QString(),
        "TrueType Font (*.ttf);;All Files (*)");

    if (filePath.isEmpty()) return;

    setStatus(QString("Loading: %1 ...").arg(filePath));
    QApplication::processEvents();

    int result = m_fontMgr->loadFont(filePath);
    if (result != TTF_DONE) {
        QMessageBox::warning(this, "Load Failed",
                             QString("Cannot load font file:\n%1\n\nError: %2")
                             .arg(filePath)
                             .arg(FontManager::errorString(result)));
        setStatus("Load failed");
        return;
    }

    setStatus(QString("Loaded: %1").arg(m_fontMgr->fullName()));
    updateFontInfo();

    // Populate glyph combo
    m_glyphCombo->blockSignals(true);
    m_glyphCombo->clear();
    for (int i = 0; i < m_fontMgr->numGlyphs(); i++) {
        ttf_glyph_t *g = m_fontMgr->glyph(i);
        QString label = QString("[%1] ").arg(i);
        if (g && g->symbol > 0) {
            if (g->symbol < 0x10000)
                label += QString("U+%1 %2").arg(g->symbol, 4, 16, QChar('0'))
                         .arg(QChar((ushort)g->symbol));
            else
                label += QString("U+%1").arg(g->symbol, 6, 16, QChar('0'));
        } else {
            label += "(unmapped)";
        }
        if (g && g->outline)
            label += QString(" [outline:%1]").arg(g->ncontours);
        else
            label += " [no outline]";
        m_glyphCombo->addItem(label, i);
    }
    m_glyphCombo->blockSignals(false);

    // Populate char map
    populateCharGrid();

    // Enable export
    m_exportObjBtn->setEnabled(true);
    m_exportSvgBtn->setEnabled(true);

    // Select first glyph with outline
    for (int i = 0; i < m_fontMgr->numGlyphs(); i++) {
        ttf_glyph_t *g = m_fontMgr->glyph(i);
        if (g && g->outline && g->ncontours > 0) {
            m_glyphCombo->setCurrentIndex(i);
            break;
        }
    }

    m_glWidget->setFontManager(m_fontMgr);
}

void MainWindow::onGlyphSelected(int glyphIndex)
{
    if (glyphIndex < 0 || !m_fontMgr->isLoaded()) return;

    m_glWidget->setGlyphIndex(glyphIndex);

    ttf_glyph_t *g = m_fontMgr->glyph(glyphIndex);
    if (!g) {
        m_glyphInfoLabel->setText("Invalid glyph");
        return;
    }

    QString info;
    info += QString("Glyph Index: %1\n").arg(glyphIndex);
    if (g->symbol > 0)
        info += QString("Unicode: U+%1\n").arg(g->symbol, 4, 16, QChar('0'));
    info += QString("Contours: %1\n").arg(g->ncontours);
    info += QString("Total Points: %1\n").arg(g->npoints);
    info += QString("Bounds: X[%1, %2] Y[%3, %4]\n")
            .arg(g->xbounds[0], 0, 'f', 3).arg(g->xbounds[1], 0, 'f', 3)
            .arg(g->ybounds[0], 0, 'f', 3).arg(g->ybounds[1], 0, 'f', 3);
    info += QString("Advance Width: %1\n").arg(g->advance, 0, 'f', 3);
    info += QString("Left Bearing: %1  Right Bearing: %2").arg(g->lbearing, 0, 'f', 3)
            .arg(g->rbearing, 0, 'f', 3);
    if (g->composite)
        info += "\n[Composite Glyph]";

    m_glyphInfoLabel->setText(info);
}

void MainWindow::onCharSelected()
{
    // handled by table click
}

void MainWindow::onCharInput()
{
    if (!m_fontMgr->isLoaded() || !m_charInput) return;

    QString text = m_charInput->text().trimmed();
    if (text.isEmpty()) return;

    uint32_t code = 0;
    bool ok = false;

    /* Try hex 0x... */
    if (text.startsWith("0x", Qt::CaseInsensitive)) {
        code = text.toUInt(&ok, 16);
    }
    /* Try decimal */
    if (!ok) {
        code = text.toUInt(&ok, 10);
    }
    /* Take first character's Unicode */
    if (!ok && !text.isEmpty()) {
        if (text.at(0).isHighSurrogate() && text.size() > 1)
            code = QChar::surrogateToUcs4(text.at(0), text.at(1));
        else
            code = text.at(0).unicode();
        ok = true;
    }

    if (!ok) {
        setStatus("Cannot parse input character");
        return;
    }

    int glyphIdx = ttf_find_glyph(m_fontMgr->font(), code);
    if (glyphIdx < 0) {
        setStatus(QString("Character not found U+%1").arg(code, 4, 16, QChar('0')));
        return;
    }

    m_glyphCombo->setCurrentIndex(glyphIdx);
    setStatus(QString("Jumped to U+%1 (glyph %2)").arg(code, 4, 16, QChar('0')).arg(glyphIdx));
}

void MainWindow::onQualityChanged(int value)
{
    m_qualityLabel->setText(QString::number(value));
    m_glWidget->setQuality(value);
}

void MainWindow::onDepthChanged(double value)
{
    m_glWidget->setDepth((float)value);
}

void MainWindow::onViewModeChanged(int index)
{
    GLWidget::ViewMode mode;
    m_depthSpin->setEnabled(index == 3);
    switch (index) {
    case 0: mode = GLWidget::ViewMesh; m_glWidget->setShowVertices(true); break;
    case 1: mode = GLWidget::View2D; m_glWidget->setShowVertices(false);  break;
    case 2: mode = GLWidget::ViewOutline; break;
    case 3: mode = GLWidget::View3D; break;
    default: mode = GLWidget::View2D; break;
    }
    m_glWidget->setViewMode(mode);
}

void MainWindow::onExportObj()
{
    if (!m_fontMgr->isLoaded()) return;

    /* Use the currently selected glyph (same as SVG export targets single glyph) */
    int gidx = m_glWidget->glyphIndex();
    if (gidx < 0) {
        m_exportStatusLabel->setText(
            QString("<b style='color:red'>✗ Export failed: Please select a glyph first</b>"));
        setStatus("OBJ export failed");
        return;
    }

    ttf_glyph_t *g = m_fontMgr->glyph(gidx);
    if (!g || !g->outline || g->ncontours <= 0) {
        m_exportStatusLabel->setText(
            QString("<b style='color:red'>✗ Export failed: Current glyph has no outline</b>"));
        setStatus("OBJ export failed");
        return;
    }

    /* Build a default file name from glyph info */
    QString defaultName;
    if (g->symbol > 0)
        defaultName = QString("glyph_%1_U+%2.obj")
                      .arg(gidx).arg(g->symbol, 4, 16, QChar('0'));
    else
        defaultName = QString("glyph_%1.obj").arg(gidx);

    QString filePath = QFileDialog::getSaveFileName(
        this, "Export OBJ File", defaultName, "Wavefront OBJ (*.obj);;All Files (*)");
    if (filePath.isEmpty()) return;

    /* ---- Build a Geometry object from the single glyph ---- */
    Geometry model;
    uint8_t quality = (uint8_t)m_exportQualitySpin->value();

    if (m_export3dCheck->isChecked())
    {
        /* ---- 3D export using ttf_glyph2mesh3d ---- */
        float depth = (float)m_depthSpin->value();
        ttf_mesh3d_t *mesh3d = nullptr;
        int res = ttf_glyph2mesh3d(g, &mesh3d, quality, 0, depth);
        if (res != TTF_DONE || !mesh3d || mesh3d->nvert < 3 || mesh3d->nfaces < 1) {
            if (mesh3d) ttf_free_mesh3d(mesh3d);
            m_exportStatusLabel->setText(
                QString("<b style='color:red'>✗ Export failed: Cannot generate 3D mesh</b>"));
            setStatus("OBJ export failed");
            return;
        }

        for (int j = 0; j < mesh3d->nvert; j++)
            model.verts_.push_back(
                VectorND<>(mesh3d->vert[j].x, mesh3d->vert[j].y, mesh3d->vert[j].z));

        for (int j = 0; j < mesh3d->nfaces; j++)
        {
            model.faces_.push_back((unsigned)mesh3d->faces[j].v1);
            model.faces_.push_back((unsigned)mesh3d->faces[j].v2);
            model.faces_.push_back((unsigned)mesh3d->faces[j].v3);
        }

        /* Copy per-face normals from mesh3d (3 normals per face) */
        model.normals_.reserve(mesh3d->nfaces);
        for (int j = 0; j < mesh3d->nfaces; j++)
        {
            /* Use the first vertex normal of each triangle */
            const auto &n = mesh3d->normals[j * 3];
            model.normals_.push_back(VectorND<>(n.x, n.y, n.z));
        }

        ttf_free_mesh3d(mesh3d);
    }
    else
    {
        /* ---- 2D export using ttf_glyph2mesh ---- */
        ttf_mesh_t *mesh = nullptr;
        int res = ttf_glyph2mesh(g, &mesh, quality, 0);
        if (res != TTF_DONE || !mesh || mesh->nvert < 3 || mesh->nfaces < 1) {
            if (mesh) ttf_free_mesh(mesh);
            m_exportStatusLabel->setText(
                QString("<b style='color:red'>✗ Export failed: Cannot generate mesh</b>"));
            setStatus("OBJ export failed");
            return;
        }

        for (int j = 0; j < mesh->nvert; j++)
            model.verts_.push_back(
                VectorND<>(mesh->vert[j].x, mesh->vert[j].y, 0.0));

        for (int j = 0; j < mesh->nfaces; j++)
        {
            model.faces_.push_back((unsigned)mesh->faces[j].v1);
            model.faces_.push_back((unsigned)mesh->faces[j].v2);
            model.faces_.push_back((unsigned)mesh->faces[j].v3);
        }

        ttf_free_mesh(mesh);
        /* normals_ stays empty -> ExportOBJ falls back to vn 0 0 1 */
    }

    if (model.verts_.empty() || model.faces_.empty())
    {
        m_exportStatusLabel->setText(
            QString("<b style='color:red'>✗ Export failed: No glyph data to export</b>"));
        setStatus("OBJ export failed");
        return;
    }

    /* ---- Write OBJ using the ExportOBJ Visitor ---- */
    try {
        model.visit(ExportOBJ(filePath.toUtf8().constData()));
        m_exportStatusLabel->setText(
            QString("<b style='color:green'>✓ OBJ exported successfully:</b> %1<br>"
                    "Vertices: %2  Triangles: %3  Size: ~%4 KB")
            .arg(filePath)
            .arg(model.verts_.size())
            .arg(model.faces_.size() / 3)
            .arg((model.verts_.size() * 72 + model.faces_.size() * 24) / 1024));
        setStatus("OBJ export succeeded");
    } catch (const std::exception &e) {
        m_exportStatusLabel->setText(
            QString("<b style='color:red'>✗ Export failed: %1</b>")
            .arg(QString::fromUtf8(e.what())));
        setStatus("OBJ export failed");
    } catch (...) {
        m_exportStatusLabel->setText(
            QString("<b style='color:red'>✗ Export failed: Unknown error</b>"));
        setStatus("OBJ export failed");
    }
}

void MainWindow::onExportSvg()
{
    if (!m_fontMgr->isLoaded() || m_glWidget->glyphIndex() < 0) return;

    int gidx = m_glWidget->glyphIndex();
    char *svgPath = m_fontMgr->glyphToSvg(gidx, 1.0f, 1.0f);
    if (!svgPath) {
        m_exportStatusLabel->setText("<b style='color:red'>✗ SVG generation failed</b>");
        return;
    }

    QString filePath = QFileDialog::getSaveFileName(
        this, "Export SVG Path", QString(), "SVG File (*.svg);;All Files (*)");
    if (filePath.isEmpty()) {
        free(svgPath);
        return;
    }

    QFile file(filePath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&file);
        out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            << "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"-1 -1 2 2\">\n"
            << svgPath << "\n"
            << "</svg>\n";
        file.close();
        m_exportStatusLabel->setText(
            QString("<b style='color:green'>✓ SVG exported successfully:</b> %1").arg(filePath));
        setStatus("SVG export succeeded");
    } else {
        m_exportStatusLabel->setText(
            QString("<b style='color:red'>✗ File write failed</b>"));
    }
    free(svgPath);
}

void MainWindow::onAbout()
{
    QMessageBox::about(this, "About TriTypeMesh GUI",
        "<h3>TriTypeMesh GUI v1.6</h3>"
        "<p>A TrueType font to mesh converter based on the TriTypeMesh library</p>"
        "<p><b>Features:</b></p>"
        "<ul>"
        "<li>Load and inspect TTF font information</li>"
        "<li>Preview glyph outlines and triangular meshes</li>"
        "<li>2D/3D mesh generation and visualization</li>"
        "<li>Export Wavefront OBJ format</li>"
        "<li>Export SVG paths</li>"
        "</ul>"
        "<p>Engine: TriTypeMesh " TRITYPEMESH_VERSION
        " (c) Sergey Fetisov</p>");
}

void MainWindow::onSearchChar()
{
    QString text = m_charSearchEdit->text().trimmed();
    if (text.isEmpty()) return;

    uint32_t code = 0;
    bool ok = false;

    // Try hex
    if (text.startsWith("0x", Qt::CaseInsensitive)) {
        code = text.toUInt(&ok, 16);
    }
    // Try decimal
    if (!ok) {
        code = text.toUInt(&ok, 10);
    }
    // Try as single character
    if (!ok && !text.isEmpty()) {
        code = text.at(0).unicode();
        ok = true;
    }

    if (!ok) return;

    // Search in table
    for (int row = 0; row < m_charTable->rowCount(); row++) {
        QTableWidgetItem *item = m_charTable->item(row, 1);
        if (item && item->text().toUInt(&ok, 16) == code) {
            m_charTable->selectRow(row);
            m_charTable->scrollToItem(item);
            // Select glyph
            QTableWidgetItem *glyphItem = m_charTable->item(row, 2);
            if (glyphItem) {
                int gidx = glyphItem->text().toInt();
                onGlyphSelected(gidx);
                m_tabs->setCurrentIndex(1);
            }
            return;
        }
    }

    setStatus(QString("Character not found U+%1").arg(code, 4, 16, QChar('0')));
}

void MainWindow::updateFontInfo()
{
    m_infoTree->clear();

    if (!m_fontMgr->isLoaded()) {
        QTreeWidgetItem *item = new QTreeWidgetItem({"Status", "No font loaded"});
        m_infoTree->addTopLevelItem(item);
        return;
    }

    auto addItem = [&](const QString &prop, const QString &val) {
        m_infoTree->addTopLevelItem(new QTreeWidgetItem({prop, val}));
    };
    auto addHeader = [&](const QString &title) {
        QTreeWidgetItem *h = new QTreeWidgetItem({title, ""});
        QFont f = h->font(0);
        f.setBold(true);
        h->setFont(0, f);
        m_infoTree->addTopLevelItem(h);
    };

    addHeader("File Info");
    addItem("File Path", m_fontMgr->font()->filename ? m_fontMgr->font()->filename : "");
    addItem("Glyph Count", QString::number(m_fontMgr->numGlyphs()));
    addItem("Char Map Count", QString::number(m_fontMgr->numChars()));

    addHeader("Name Info");
    addItem("Full Name", m_fontMgr->fullName());
    addItem("Family", m_fontMgr->familyName());
    addItem("Style", m_fontMgr->styleName());
    addItem("Copyright", m_fontMgr->copyright());
    addItem("Version", m_fontMgr->version());
    addItem("Designer", m_fontMgr->designer());
    addItem("Manufacturer", m_fontMgr->manufacturer());

    addHeader("Metrics");
    const ttf_t *f = m_fontMgr->font();
    addItem("Ascender", QString::number(f->hhea.ascender, 'f', 3));
    addItem("Descender", QString::number(f->hhea.descender, 'f', 3));
    addItem("Line Gap", QString::number(f->hhea.lineGap, 'f', 3));
    addItem("Max Advance Width", QString::number(f->hhea.advanceWidthMax, 'f', 3));

    addHeader("OS/2 Info");
    addItem("Weight Class", QString::number(f->os2.usWeightClass));
    addItem("Width Class", QString::number(f->os2.usWidthClass));
    addItem("Typo Ascender", QString::number(f->os2.sTypoAscender, 'f', 3));
    addItem("Typo Descender", QString::number(f->os2.sTypoDescender, 'f', 3));
    addItem("Win Ascent", QString::number(f->os2.usWinAscent));
    addItem("Win Descent", QString::number(f->os2.usWinDescent));

    addHeader("Style Flags");
    auto addStyle = [&](const QString &name, bool val) {
        addItem(name, val ? "Yes" : "No");
    };
    addStyle("Bold", f->head.macStyle.bold);
    addStyle("Italic", f->head.macStyle.italic);
    addStyle("Underline", f->head.macStyle.underline);
    addStyle("Outline", f->head.macStyle.outline);
    addStyle("Shadow", f->head.macStyle.shadow);
}

void MainWindow::populateCharGrid()
{
    if (!m_fontMgr->isLoaded()) {
        m_charTable->setRowCount(0);
        return;
    }

    const ttf_t *f = m_fontMgr->font();
    int nchars = f->nchars;
    m_charTable->setRowCount(nchars);

    for (int i = 0; i < nchars; i++) {
        uint32_t code = f->chars[i];
        uint32_t glyphIdx = f->char2glyph[i];

        // Character column
        QString charStr;
        if (code < 0x10000 && code >= 0x20 && code != 0x7F) {
            if (QChar::isPrint((ushort)code))
                charStr = QChar((ushort)code);
            else
                charStr = QString("�");
        } else if (code >= 0x10000) {
            // Supplementary plane - use surrogate pair
            QChar high = QChar::highSurrogate(code);
            QChar low = QChar::lowSurrogate(code);
            charStr = QString(high) + QString(low);
        } else {
            charStr = QString("␀");
        }

        m_charTable->setItem(i, 0, new QTableWidgetItem(charStr));
        m_charTable->setItem(i, 1, new QTableWidgetItem(
            QString("U+%1").arg(code, 4, 16, QChar('0'))));
        m_charTable->setItem(i, 2, new QTableWidgetItem(QString::number(glyphIdx)));
    }
}

void MainWindow::refreshGlyphView()
{
    m_glWidget->update();
}

void MainWindow::setStatus(const QString &msg)
{
    m_statusLabel->setText(msg);
    statusBar()->showMessage(msg, 5000);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    QMainWindow::closeEvent(event);
}
