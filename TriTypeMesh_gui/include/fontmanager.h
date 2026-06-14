#ifndef FONTMANAGER_H
#define FONTMANAGER_H

#include <QString>
#include <QVector>
#include <QStringList>
#include "TriTypeMesh.h"

class FontManager {
public:
    FontManager();
    ~FontManager();

    int loadFont(const QString &filePath);
    void unloadFont();

    bool isLoaded() const { return m_font != nullptr; }
    const ttf_t *font() const { return m_font; }
    ttf_t *fontMut() { return m_font; }

    // Font info
    QString familyName() const;
    QString styleName() const;
    QString fullName() const;
    QString copyright() const;
    QString version() const;
    QString designer() const;
    QString description() const;
    QString manufacturer() const;
    QString license() const;
    int numGlyphs() const;
    int numChars() const;

    // Metrics
    float unitsPerEm() const;
    float ascender() const;
    float descender() const;
    float lineGap() const;
    float weightClass() const;

    // Glyph access
    int findGlyph(uint32_t utf32) const;
    ttf_glyph_t *glyph(int index);

    // Mesh generation
    ttf_mesh_t *glyphToMesh(int glyphIndex, uint8_t quality = 50, int features = 0);
    ttf_mesh3d_t *glyphToMesh3D(int glyphIndex, uint8_t quality = 50,
                                 int features = 0, float depth = 0.5f);

    // SVG
    char *glyphToSvg(int glyphIndex, float xscale = 1.0f, float yscale = 1.0f);

    // Error description
    static QString errorString(int code);

    QString lastError() const { return m_lastError; }

private:
    ttf_t *m_font;
    QString m_lastError;
};

// Helper: approximate unitsPerEm from head table
inline float get_units_per_em(const ttf_t *font) {
    (void)font;
    return 1000.0f; // Will be refined from head table
}

#endif // FONTMANAGER_H
