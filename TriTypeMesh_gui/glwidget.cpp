#include "glwidget.h"
#include "fontmanager.h"

#include <QPainterPath>
#include <QPen>
#include <QBrush>
#include <QtMath>
#include <cmath>

GLWidget::GLWidget(QWidget *parent)
    : QWidget(parent)
    , m_fontMgr(nullptr)
    , m_glyphIndex(-1)
    , m_quality(50)
    , m_depth(0.3f)
    , m_viewMode(ViewMesh)
    , m_showWireframe(true)
    , m_showVertices(true)
    , m_autoFit(true)
    , m_zoom(1.0f)
    , m_panX(0.0f), m_panY(0.0f)
    , m_dragging(false)
    , m_cachedMesh2D(nullptr)
    , m_cachedMesh3D(nullptr)
    , m_cachedQuality(0)
    , m_cachedGlyph(-1)
{
    setMinimumSize(400, 300);
    setMouseTracking(true);
    setAutoFillBackground(true);
    QPalette pal = palette();
    pal.setColor(QPalette::Window, Qt::white);
    setPalette(pal);
}

void GLWidget::setFontManager(FontManager *fm)
{
    m_fontMgr = fm;
    clearCache();
    update();
}

void GLWidget::setGlyphIndex(int index)
{
    m_glyphIndex = index;
    clearCache();
    m_zoom = 1.0f;
    m_panX = m_panY = 0.0f;
    m_viewer3D.resetCamera();
    update();
}

void GLWidget::setQuality(int quality)
{
    m_quality = qBound(8, quality, 128);
    clearCache();
    update();
}

void GLWidget::setDepth(float depth)
{
    m_depth = depth;
    clearCache();
    update();
}

void GLWidget::setViewMode(ViewMode mode)
{
    m_viewMode = mode;
    clearCache();
    update();
}

void GLWidget::setShowWireframe(bool show)
{
    m_showWireframe = show;
    m_viewer3D.setShowWireframe(show);
    update();
}

void GLWidget::setShowVertices(bool show)
{
    m_showVertices = show;
    m_viewer3D.setShowSolid(show);
    update();
}

void GLWidget::setAutoFit(bool fit)
{
    m_autoFit = fit;
    if (fit) { m_zoom = 1.0f; m_panX = m_panY = 0.0f; m_viewer3D.resetCamera(); }
    update();
}

/* ════════════════════════════════════════════
 * Coordinate transform & bounds
 * ════════════════════════════════════════════ */

QRectF GLWidget::calcBoundRect() const
{
    if (!m_fontMgr || !m_fontMgr->isLoaded() || m_glyphIndex < 0)
        return QRectF(-1, -1, 2, 2);

    ttf_glyph_t *g = m_fontMgr->glyph(m_glyphIndex);
    if (!g) return QRectF(-1, -1, 2, 2);

    float x0 = g->xbounds[0];
    float x1 = g->xbounds[1];
    float y0 = g->ybounds[0];
    float y1 = g->ybounds[1];

    if (x1 - x0 < 0.001f) { x0 -= 0.5f; x1 += 0.5f; }
    if (y1 - y0 < 0.001f) { y0 -= 0.5f; y1 += 0.5f; }

    float margin = qMax(x1 - x0, y1 - y0) * 0.1f;
    return QRectF(x0 - margin, y0 - margin,
                  x1 - x0 + 2 * margin, y1 - y0 + 2 * margin);
}

void GLWidget::applyTransform(float &x, float &y, const QRectF &rect) const
{
    float scale = m_zoom * qMin((float)width() / (float)rect.width(),
                                 (float)height() / (float)rect.height()) * 0.85f;
    float cx = width() / 2.0f + m_panX;
    float cy = height() / 2.0f + m_panY;
    x = cx + (x - (float)rect.center().x()) * scale;
    y = cy - (y - (float)rect.center().y()) * scale; /* Flip Y */
}

/* ════════════════════════════════════════════
 * Viewport center crosshair
 * ════════════════════════════════════════════ */

static void drawCrosshair(QPainter &p, int w, int h)
{
    const int len = 12;
    const int cx  = w / 2;
    const int cy  = h / 2;

    QPen pen(QColor(220, 40, 40), 2.0);
    p.setPen(pen);

    /* Horizontal line */
    p.drawLine(cx - len, cy, cx + len, cy);
    /* Vertical line */
    p.drawLine(cx, cy - len, cx, cy + len);

    /* Center dot */
    p.setBrush(QColor(220, 40, 40));
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(cx, cy), 2.5, 2.5);
}

/* ════════════════════════════════════════════
 * Paint entry
 * ════════════════════════════════════════════ */

void GLWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(245, 245, 250));

    if (!m_fontMgr || !m_fontMgr->isLoaded() || m_glyphIndex < 0) {
        p.setPen(Qt::gray);
        p.drawText(rect(), Qt::AlignCenter,
                   !m_fontMgr ? "Please load a font file first" : "Please select a glyph");
        return;
    }

    switch (m_viewMode) {
    case ViewOutline:
        drawOutline(p, calcBoundRect());
        break;

    case View2D:
    case ViewMesh:
        drawMesh2D(p, calcBoundRect());
        break;

    case View3D:
        /* 3D mode delegated to MeshViewer3D */
        updateCache();
        if (m_cachedMesh3D) {
            m_viewer3D.setMesh(m_cachedMesh3D);
            m_viewer3D.render(p, width(), height());
            return; /* MeshViewer3D draws crosshair internally */
        } else {
            drawOutline(p, calcBoundRect());
        }
        break;
    }

    /* Draw crosshair in 2D / outline modes */
    drawCrosshair(p, width(), height());
}

/* ════════════════════════════════════════════
 * 2D rendering: outline / mesh fill / wireframe
 * ════════════════════════════════════════════ */

void GLWidget::drawOutline(QPainter &p, const QRectF &rect)
{
    ttf_glyph_t *g = m_fontMgr->glyph(m_glyphIndex);
    if (!g || !g->outline) return;

    ttf_outline_t *o = ttf_splitted_outline(g);
    if (!o) return;

    /* Fill (even-odd rule) */
    QPainterPath fillPath;
    for (int i = 0; i < o->ncontours; i++) {
        int len = o->cont[i].length;
        if (len < 2) continue;
        QPainterPath subPath;
        float sx = o->cont[i].pt[0].x;
        float sy = o->cont[i].pt[0].y;
        applyTransform(sx, sy, rect);
        subPath.moveTo(sx, sy);

        int j = 0;
        while (j < len) {
            if (j == len - 1) break;
            if (o->cont[i].pt[j + 1].onc) {
                j++;
                float x = o->cont[i].pt[j].x;
                float y = o->cont[i].pt[j].y;
                applyTransform(x, y, rect);
                subPath.lineTo(x, y);
                continue;
            }
            if (j == len - 2) {
                j++;
                float x1 = o->cont[i].pt[j].x;
                float y1 = o->cont[i].pt[j].y;
                float x2 = o->cont[i].pt[0].x;
                float y2 = o->cont[i].pt[0].y;
                applyTransform(x1, y1, rect);
                applyTransform(x2, y2, rect);
                subPath.quadTo(x1, y1, x2, y2);
                break;
            } else {
                j++;
                float x1 = o->cont[i].pt[j].x;
                float y1 = o->cont[i].pt[j].y;
                j++;
                float x2 = o->cont[i].pt[j].x;
                float y2 = o->cont[i].pt[j].y;
                applyTransform(x1, y1, rect);
                applyTransform(x2, y2, rect);
                subPath.quadTo(x1, y1, x2, y2);
            }
        }
        subPath.closeSubpath();
        fillPath.addPath(subPath);
    }

    if (m_showVertices) {
        p.fillPath(fillPath, QColor(60, 120, 200, 60));
    }
    p.setPen(QPen(QColor(40, 80, 160), 1.8));
    p.setBrush(Qt::NoBrush);
    p.drawPath(fillPath);

    ttf_free_outline(o);
}

void GLWidget::drawMesh2D(QPainter &p, const QRectF &rect)
{
    updateCache();
    ttf_glyph_t *g = m_fontMgr->glyph(m_glyphIndex);
    if (!g) return;

    if (m_viewMode == ViewOutline) {
        drawOutline(p, rect);
        return;
    }

    if (!m_cachedMesh2D) {
        drawOutline(p, rect);
        return;
    }

    ttf_mesh_t *mesh = m_cachedMesh2D;

    /* Triangle fill */
    if (m_showVertices) {
        p.setPen(Qt::NoPen);
        for (int i = 0; i < mesh->nfaces; i++) {
            float v1x = mesh->vert[mesh->faces[i].v1].x;
            float v1y = mesh->vert[mesh->faces[i].v1].y;
            float v2x = mesh->vert[mesh->faces[i].v2].x;
            float v2y = mesh->vert[mesh->faces[i].v2].y;
            float v3x = mesh->vert[mesh->faces[i].v3].x;
            float v3y = mesh->vert[mesh->faces[i].v3].y;
            applyTransform(v1x, v1y, rect);
            applyTransform(v2x, v2y, rect);
            applyTransform(v3x, v3y, rect);

            /* Area-based shading */
            float area = qAbs((mesh->vert[mesh->faces[i].v1].x *
                              (mesh->vert[mesh->faces[i].v2].y - mesh->vert[mesh->faces[i].v3].y) +
                              mesh->vert[mesh->faces[i].v2].x *
                              (mesh->vert[mesh->faces[i].v3].y - mesh->vert[mesh->faces[i].v1].y) +
                              mesh->vert[mesh->faces[i].v3].x *
                              (mesh->vert[mesh->faces[i].v1].y - mesh->vert[mesh->faces[i].v2].y)) * 0.5f);
            int intensity = qBound(0, 200 - (int)(area * 500), 220);
            p.setBrush(QColor(60, intensity, 180, 180));

            QPolygonF tri;
            tri << QPointF(v1x, v1y) << QPointF(v2x, v2y) << QPointF(v3x, v3y);
            p.drawPolygon(tri);
        }
    }

    /* Wireframe */
    if (m_showWireframe) {
        p.setPen(QPen(QColor(30, 60, 140, 80), 1.0));
        p.setBrush(Qt::NoBrush);
        for (int i = 0; i < mesh->nfaces; i++) {
            float v1x, v1y, v2x, v2y, v3x, v3y;
            v1x = mesh->vert[mesh->faces[i].v1].x; v1y = mesh->vert[mesh->faces[i].v1].y;
            v2x = mesh->vert[mesh->faces[i].v2].x; v2y = mesh->vert[mesh->faces[i].v2].y;
            v3x = mesh->vert[mesh->faces[i].v3].x; v3y = mesh->vert[mesh->faces[i].v3].y;
            applyTransform(v1x, v1y, rect);
            applyTransform(v2x, v2y, rect);
            applyTransform(v3x, v3y, rect);
            p.drawLine(QPointF(v1x, v1y), QPointF(v2x, v2y));
            p.drawLine(QPointF(v2x, v2y), QPointF(v3x, v3y));
            p.drawLine(QPointF(v3x, v3y), QPointF(v1x, v1y));
        }
    }
}

/* ════════════════════════════════════════════
 * Cache management
 * ════════════════════════════════════════════ */

void GLWidget::updateCache()
{
    if (!m_fontMgr || !m_fontMgr->isLoaded() || m_glyphIndex < 0)
        return;

    if (m_cachedGlyph == m_glyphIndex && m_cachedQuality == m_quality)
        return;

    clearCache();
    m_cachedGlyph = m_glyphIndex;
    m_cachedQuality = m_quality;

    if (m_viewMode == View3D && m_depth > 0) {
        m_cachedMesh3D = m_fontMgr->glyphToMesh3D(
            m_glyphIndex, (uint8_t)m_quality, 0, m_depth);
    } else {
        m_cachedMesh2D = m_fontMgr->glyphToMesh(
            m_glyphIndex, (uint8_t)m_quality, 0);
    }
}

void GLWidget::clearCache()
{
    if (m_cachedMesh2D) { ttf_free_mesh(m_cachedMesh2D);   m_cachedMesh2D = nullptr; }
    if (m_cachedMesh3D) { ttf_free_mesh3d(m_cachedMesh3D); m_cachedMesh3D = nullptr; }
    m_cachedGlyph = -1;
    m_cachedQuality = 0;
}

/* ════════════════════════════════════════════
 * Event handling
 * ════════════════════════════════════════════ */

void GLWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    update();
}

void GLWidget::wheelEvent(QWheelEvent *event)
{
    float delta = event->angleDelta().y();

    if (m_viewMode == View3D) {
        /* 3D mode: zoom through MeshViewer3D */
        if (delta > 0) m_viewer3D.zoom(1.15f);
        else           m_viewer3D.zoom(1.0f / 1.15f);
    } else {
        if (delta > 0) m_zoom *= 1.15f;
        else           m_zoom /= 1.15f;
        m_zoom = qBound(0.1f, m_zoom, 20.0f);
        m_autoFit = false;
    }
    update();
}

void GLWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_lastMousePos = event->pos();
        setCursor(Qt::ClosedHandCursor);
    }
}

void GLWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_dragging) return;

    QPoint delta = event->pos() - m_lastMousePos;

    if (m_viewMode == View3D) {
        /* 3D mode: drag to rotate */
        float angleX = -delta.y() * 0.01f;
        float angleY =  delta.x() * 0.01f;
        m_viewer3D.rotate(angleX, angleY);
    } else {
        m_panX += delta.x();
        m_panY += delta.y();
        m_autoFit = false;
    }

    m_lastMousePos = event->pos();
    update();
}

void GLWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = false;
        setCursor(Qt::ArrowCursor);
    }
}
