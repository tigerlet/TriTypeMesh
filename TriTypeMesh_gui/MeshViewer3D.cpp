#include "MeshViewer3D.h"
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <cstdlib>

MeshViewer3D::MeshViewer3D()
    : m_mesh(nullptr)
    , m_zoom(1.0f)
    , m_panX(0.0f), m_panY(0.0f)
    , m_rotX(0.0f), m_rotY(0.4f)
    , m_showWire(true)
    , m_showSolid(true)
    , m_showAxes(true)
    , m_showInfo(true)
    , m_centerX(0), m_centerY(0), m_centerZ(0)
    , m_frontColor(60, 130, 220)
    , m_backColor(100, 160, 220)
    , m_wireColor(20, 50, 120)
{
}

void MeshViewer3D::setMesh(const ttf_mesh3d_t *mesh)
{
    m_mesh = mesh;

    /* Compute mesh bounding box center */
    if (mesh && mesh->nvert > 0) {
        float x0 = mesh->vert[0].x, x1 = mesh->vert[0].x;
        float y0 = mesh->vert[0].y, y1 = mesh->vert[0].y;
        float z0 = mesh->vert[0].z, z1 = mesh->vert[0].z;
        for (int i = 1; i < mesh->nvert; i++) {
            if (mesh->vert[i].x < x0) x0 = mesh->vert[i].x;
            if (mesh->vert[i].x > x1) x1 = mesh->vert[i].x;
            if (mesh->vert[i].y < y0) y0 = mesh->vert[i].y;
            if (mesh->vert[i].y > y1) y1 = mesh->vert[i].y;
            if (mesh->vert[i].z < z0) z0 = mesh->vert[i].z;
            if (mesh->vert[i].z > z1) z1 = mesh->vert[i].z;
        }
        m_centerX = (x0 + x1) * 0.5f;
        m_centerY = (y0 + y1) * 0.5f;
        m_centerZ = (z0 + z1) * 0.5f;
    }
}

void MeshViewer3D::resetCamera()
{
    m_zoom   = 1.0f;
    m_panX   = 0.0f;
    m_panY   = 0.0f;
    m_rotX   = 0.0f;
    m_rotY   = 0.4f;
}

void MeshViewer3D::zoom(float factor)
{
    m_zoom = qBound(0.05f, m_zoom * factor, 50.0f);
}

void MeshViewer3D::pan(float dx, float dy)
{
    m_panX += dx;
    m_panY += dy;
}

void MeshViewer3D::rotate(float angleX, float angleY)
{
    m_rotX = qBound(-1.5f, m_rotX + angleX, 1.5f);
    m_rotY += angleY;
}

/* ═══════════════════════════════════════════════════
 * Projection: model coords (x,y,z) → screen pixel coords
 * Uses Euler-angle rotation (X then Y) + orthographic projection
 * ═══════════════════════════════════════════════════ */
QPointF MeshViewer3D::project(float x, float y, float z, int w, int h) const
{
    /* Translate to center */
    x -= m_centerX;
    y -= m_centerY;
    z -= m_centerZ;

    float cosX = std::cos(m_rotX), sinX = std::sin(m_rotX);
    float cosY = std::cos(m_rotY), sinY = std::sin(m_rotY);

    /* Rotate */
    float rx =  cosY * x + sinX * sinY * y - cosX * sinY * z;
    float ry =  0.0f   + cosX          * y + sinX          * z;

    float scale = m_zoom * qMin(w, h) * 0.4f;
    float sx = w / 2.0f + rx * scale + m_panX;
    float sy = h / 2.0f - ry * scale + m_panY;

    return QPointF(sx, sy);
}

/* Returns face center depth in view direction (larger = closer to viewer) */
static float faceDepth(const ttf_mesh3d_t *m, int fi,
                       float cosX, float sinX, float cosY, float sinY)
{
    const int v1 = m->faces[fi].v1;
    const int v2 = m->faces[fi].v2;
    const int v3 = m->faces[fi].v3;

    /* Center coordinates */
    float cx = (m->vert[v1].x + m->vert[v2].x + m->vert[v3].x) / 3.0f;
    float cy = (m->vert[v1].y + m->vert[v2].y + m->vert[v3].y) / 3.0f;
    float cz = (m->vert[v1].z + m->vert[v2].z + m->vert[v3].z) / 3.0f;

    /* View direction: rotated Z component points toward viewer */
    return -cosX * sinY * cx + sinX * cy + cosX * cosY * cz;
}

/* ═══════════════════════════════════════════════════
 * Render entry — uses painter's algorithm (depth sort)
 * ═══════════════════════════════════════════════════ */
void MeshViewer3D::render(QPainter &p, int w, int h) const
{
    if (!m_mesh || m_mesh->nvert < 3 || m_mesh->nfaces < 1)
    {
        if (m_showInfo) {
            p.setPen(Qt::gray);
            p.drawText(QRect(0, 0, w, h), Qt::AlignCenter,
                       m_mesh ? "Insufficient mesh data" : "No 3D mesh");
        }
        return;
    }

    p.setRenderHint(QPainter::Antialiasing);

    /* ── Face depth sort ── */
    const int nf = m_mesh->nfaces;
    QVector<int> order(nf);
    for (int i = 0; i < nf; i++) order[i] = i;

    float cosX = std::cos(m_rotX), sinX = std::sin(m_rotX);
    float cosY = std::cos(m_rotY), sinY = std::sin(m_rotY);

    std::sort(order.begin(), order.end(),
             [&](int a, int b) {
                 return faceDepth(m_mesh, a, cosX, sinX, cosY, sinY) <
                        faceDepth(m_mesh, b, cosX, sinX, cosY, sinY);
             });

    /* ── Solid rendering (back to front after depth sort) ── */
    if (m_showSolid) {
        p.setPen(Qt::NoPen);
        for (int idx = 0; idx < nf; idx++) {
            const int fi = order[idx];
            const int v1 = m_mesh->faces[fi].v1;
            const int v2 = m_mesh->faces[fi].v2;
            const int v3 = m_mesh->faces[fi].v3;

            QPointF p1 = project(m_mesh->vert[v1].x, m_mesh->vert[v1].y,
                                 m_mesh->vert[v1].z, w, h);
            QPointF p2 = project(m_mesh->vert[v2].x, m_mesh->vert[v2].y,
                                 m_mesh->vert[v2].z, w, h);
            QPointF p3 = project(m_mesh->vert[v3].x, m_mesh->vert[v3].y,
                                 m_mesh->vert[v3].z, w, h);

            /* Normal shading */
            float shade = 0.55f;
            if (m_mesh->normals) {
                float nx = m_mesh->normals[fi * 3].x;
                float ny = m_mesh->normals[fi * 3].y;
                float nz = m_mesh->normals[fi * 3].z;
                /* Rotate normal to view space, take Z component */
                float rnz = -cosX * sinY * nx + sinX * ny + cosX * cosY * nz;
                shade = qBound(0.25f, 0.5f + rnz * 0.5f, 1.0f);
            }

            /* Distinguish light/dark (top face bright, bottom face dark, side in-between) */
            float nz = m_mesh->normals ? m_mesh->normals[fi * 3].z : 0;
            QColor base = (nz > 0.3f) ? m_frontColor :   /* top face / upward side */
                          (nz < -0.3f) ? m_backColor :    /* bottom face / downward side */
                          QColor(80, 140, 200);           /* vertical side */

            int r = qBound(0, (int)(base.red()   * shade), 255);
            int g = qBound(0, (int)(base.green() * shade), 255);
            int b = qBound(0, (int)(base.blue()  * shade), 255);
            p.setBrush(QColor(r, g, b, 220));

            QPolygonF tri;
            tri << p1 << p2 << p3;
            p.drawPolygon(tri);
        }
    }

    /* ── Wireframe ── */
    if (m_showWire) {
        QColor wc = m_wireColor;
        wc.setAlpha(70);
        p.setPen(QPen(wc, 0.8));
        p.setBrush(Qt::NoBrush);

        for (int i = 0; i < nf; i++) {
            const int v1 = m_mesh->faces[i].v1;
            const int v2 = m_mesh->faces[i].v2;
            const int v3 = m_mesh->faces[i].v3;
            QPointF p1 = project(m_mesh->vert[v1].x, m_mesh->vert[v1].y,
                                 m_mesh->vert[v1].z, w, h);
            QPointF p2 = project(m_mesh->vert[v2].x, m_mesh->vert[v2].y,
                                 m_mesh->vert[v2].z, w, h);
            QPointF p3 = project(m_mesh->vert[v3].x, m_mesh->vert[v3].y,
                                 m_mesh->vert[v3].z, w, h);
            p.drawLine(p1, p2);
            p.drawLine(p2, p3);
            p.drawLine(p3, p1);
        }
    }

    drawAxes(p, w, h);
    drawInfo(p, w, h);

    /* Viewport center crosshair */
    {
        const int len = 12;
        QPen pen(QColor(220, 40, 40), 2.0);
        p.setPen(pen);
        p.drawLine(w / 2 - len, h / 2, w / 2 + len, h / 2);
        p.drawLine(w / 2, h / 2 - len, w / 2, h / 2 + len);
        p.setBrush(QColor(220, 40, 40));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(w / 2, h / 2), 2.5, 2.5);
    }
}

/* ═══════════════════════════════════════════════════
 * Axis indicator
 * ═══════════════════════════════════════════════════ */
void MeshViewer3D::drawAxes(QPainter &p, int w, int h) const
{
    if (!m_showAxes) return;

    const float axisLen = 0.6f;
    const int margin = 30;
    const int ox = margin;
    const int oy = h - margin;

    auto axisProj = [&](float x, float y, float z) -> QPointF {
        float cosX = std::cos(m_rotX), sinX = std::sin(m_rotX);
        float cosY = std::cos(m_rotY), sinY = std::sin(m_rotY);
        float rx =  cosY * x + sinX * sinY * y - cosX * sinY * z;
        float ry =  cosX * y + sinX * z;
        float s = 60.0f;
        return QPointF(ox + rx * s, oy - ry * s);
    };

    QPointF orig = axisProj(0, 0, 0);

    auto drawOne = [&](const QPointF &end, const QColor &c, const QString &label) {
        p.setPen(QPen(c, 2.5));
        p.drawLine(orig, end);
        p.setPen(c);
        p.setFont(QFont("Sans", 10, QFont::Bold));
        p.drawText(end + QPointF(4, 4), label);
    };

    drawOne(axisProj(axisLen, 0, 0), QColor(220, 50, 50),  "X");
    drawOne(axisProj(0, axisLen, 0), QColor(50, 200, 50),  "Y");
    drawOne(axisProj(0, 0, axisLen), QColor(50, 100, 220), "Z");

    p.setBrush(Qt::white);
    p.setPen(Qt::NoPen);
    p.drawEllipse(orig, 3, 3);
}

/* ═══════════════════════════════════════════════════
 * Info overlay
 * ═══════════════════════════════════════════════════ */
void MeshViewer3D::drawInfo(QPainter &p, int w, int h) const
{
    if (!m_showInfo || !m_mesh) return;

    p.setPen(Qt::black);
    p.setFont(QFont("Sans", 10));

    QStringList lines;
    lines << QString("Vertices: %1").arg(m_mesh->nvert);
    lines << QString("Triangles: %1").arg(m_mesh->nfaces);
    lines << QString("Zoom: %1%").arg((int)(m_zoom * 100));

    int x = w - 150;
    int y = 18;
    for (const auto &line : lines) {
        p.drawText(x, y, line);
        y += 18;
    }
}
