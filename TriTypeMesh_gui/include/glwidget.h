#ifndef GLWIDGET_H
#define GLWIDGET_H

#include <QWidget>
#include <QPainter>
#include <QImage>
#include <QMouseEvent>
#include <QWheelEvent>
#include "TriTypeMesh.h"
#include "MeshViewer3D.h"

// Forward declare
class FontManager;

class GLWidget : public QWidget {
    Q_OBJECT
public:
    explicit GLWidget(QWidget *parent = nullptr);

    enum ViewMode {
        View2D,       /* Wireframe mode */
        ViewMesh,     /* Fill + wireframe mode */
        ViewOutline,  /* Pure outline */
        View3D        /* 3D mesh (delegated to MeshViewer3D) */
    };

    void setFontManager(FontManager *fm);
    void setGlyphIndex(int index);
    void setQuality(int quality);
    void setDepth(float depth);
    void setViewMode(ViewMode mode);
    void setShowWireframe(bool show);
    void setShowVertices(bool show);
    void setAutoFit(bool fit);

    ViewMode viewMode() const { return m_viewMode; }
    int quality() const { return m_quality; }
    float depth() const { return m_depth; }
    int glyphIndex() const { return m_glyphIndex; }

    /* Expose MeshViewer3D for fine-tuning by main window */
    MeshViewer3D &meshViewer3D() { return m_viewer3D; }

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    /* ---------- 2D / Outline Rendering ---------- */
    void drawOutline(QPainter &p, const QRectF &rect);
    void drawMesh2D(QPainter &p, const QRectF &rect);

    void applyTransform(float &x, float &y, const QRectF &rect) const;
    QRectF calcBoundRect() const;

    FontManager *m_fontMgr;
    int m_glyphIndex;
    int m_quality;
    float m_depth;
    ViewMode m_viewMode;
    bool m_showWireframe;
    bool m_showVertices;
    bool m_autoFit;

    /* ---------- Interaction (2D pan/zoom) ---------- */
    float m_zoom;
    float m_panX, m_panY;
    bool m_dragging;
    QPoint m_lastMousePos;

    /* ---------- 3D Renderer ---------- */
    MeshViewer3D m_viewer3D;

    /* ---------- Cache ---------- */
    ttf_mesh_t   *m_cachedMesh2D;
    ttf_mesh3d_t *m_cachedMesh3D;
    int m_cachedQuality;
    int m_cachedGlyph;

    void updateCache();
    void clearCache();
};

#endif // GLWIDGET_H
