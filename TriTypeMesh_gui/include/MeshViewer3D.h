#ifndef MESHVIEWER3D_H
#define MESHVIEWER3D_H

#include <QPointF>
#include <QColor>
#include <QVector>
#include "TriTypeMesh.h"

class QPainter;

/**
 * @brief 3D mesh rendering engine
 *
 * Applies Euler-angle rotation projection to ttf_mesh3d_t (top + bottom + side faces)
 * and uses the painter's algorithm (depth sort) to correctly render all triangles.
 */
class MeshViewer3D
{
public:
    MeshViewer3D();

    void setMesh(const ttf_mesh3d_t *mesh);
    const ttf_mesh3d_t *mesh() const { return m_mesh; }

    /* ---- Camera ---- */
    void resetCamera();
    void zoom(float factor);
    void pan(float dx, float dy);
    void rotate(float angleX, float angleY);
    float zoomLevel() const { return m_zoom; }

    /* ---- Render Options ---- */
    void setShowWireframe(bool on)  { m_showWire = on; }
    void setShowSolid(bool on)      { m_showSolid = on; }
    void setShowAxes(bool on)       { m_showAxes = on; }
    void setShowInfo(bool on)       { m_showInfo = on; }
    bool showWireframe() const { return m_showWire; }
    bool showSolid()      const { return m_showSolid; }

    /* ---- Colors ---- */
    void setFrontColor(const QColor &c) { m_frontColor = c; }
    void setBackColor(const QColor &c)  { m_backColor  = c; }
    void setWireColor(const QColor &c)  { m_wireColor  = c; }

    /** Render entry point */
    void render(QPainter &painter, int widgetWidth, int widgetHeight) const;

private:
    QPointF project(float x, float y, float z, int w, int h) const;
    void drawAxes(QPainter &p, int w, int h) const;
    void drawInfo(QPainter &p, int w, int h) const;

    const ttf_mesh3d_t *m_mesh;

    float m_centerX, m_centerY, m_centerZ; /* mesh bounding box center */

    float m_zoom;
    float m_panX, m_panY;
    float m_rotX, m_rotY;

    bool m_showWire;
    bool m_showSolid;
    bool m_showAxes;
    bool m_showInfo;

    QColor m_frontColor;
    QColor m_backColor;
    QColor m_wireColor;
};

#endif // MESHVIEWER3D_H
