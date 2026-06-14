#include "fontmanager.h"
#include <QDebug>
#include <cstring>

FontManager::FontManager()
    : m_font(nullptr)
{
}

FontManager::~FontManager()
{
    unloadFont();
}

int FontManager::loadFont(const QString &filePath)
{
    unloadFont();

    QByteArray pathBytes = filePath.toUtf8();
    int result = ttf_load_from_file(pathBytes.constData(), &m_font, false);

    if (result != TTF_DONE) {
        m_lastError = errorString(result);
        m_font = nullptr;
    }

    return result;
}

void FontManager::unloadFont()
{
    if (m_font) {
        ttf_free(m_font);
        m_font = nullptr;
    }
}

QString FontManager::familyName() const
{
    if (!m_font || !m_font->names.family) return QString();
    return QString::fromUtf8(m_font->names.family);
}

QString FontManager::styleName() const
{
    if (!m_font || !m_font->names.subfamily) return QString();
    return QString::fromUtf8(m_font->names.subfamily);
}

QString FontManager::fullName() const
{
    if (!m_font || !m_font->names.full_name) return QString();
    return QString::fromUtf8(m_font->names.full_name);
}

QString FontManager::copyright() const
{
    if (!m_font || !m_font->names.copyright) return QString();
    return QString::fromUtf8(m_font->names.copyright);
}

QString FontManager::version() const
{
    if (!m_font || !m_font->names.version) return QString();
    return QString::fromUtf8(m_font->names.version);
}

QString FontManager::designer() const
{
    if (!m_font || !m_font->names.designer) return QString();
    return QString::fromUtf8(m_font->names.designer);
}

QString FontManager::description() const
{
    if (!m_font || !m_font->names.description) return QString();
    return QString::fromUtf8(m_font->names.description);
}

QString FontManager::manufacturer() const
{
    if (!m_font || !m_font->names.manufacturer) return QString();
    return QString::fromUtf8(m_font->names.manufacturer);
}

QString FontManager::license() const
{
    if (!m_font || !m_font->names.license_desc) return QString();
    return QString::fromUtf8(m_font->names.license_desc);
}

int FontManager::numGlyphs() const
{
    return m_font ? m_font->nglyphs : 0;
}

int FontManager::numChars() const
{
    return m_font ? m_font->nchars : 0;
}

float FontManager::unitsPerEm() const
{
    return 1000.0f; // All values are already scaled to EM
}

float FontManager::ascender() const
{
    return m_font ? m_font->hhea.ascender : 0;
}

float FontManager::descender() const
{
    return m_font ? m_font->hhea.descender : 0;
}

float FontManager::lineGap() const
{
    return m_font ? m_font->hhea.lineGap : 0;
}

float FontManager::weightClass() const
{
    return m_font ? m_font->os2.usWeightClass : 0;
}

int FontManager::findGlyph(uint32_t utf32) const
{
    if (!m_font) return -1;
    return ttf_find_glyph(m_font, utf32);
}

ttf_glyph_t *FontManager::glyph(int index)
{
    if (!m_font || index < 0 || index >= m_font->nglyphs) return nullptr;
    return &m_font->glyphs[index];
}

ttf_mesh_t *FontManager::glyphToMesh(int glyphIndex, uint8_t quality, int features)
{
    if (!m_font || glyphIndex < 0 || glyphIndex >= m_font->nglyphs)
        return nullptr;

    ttf_mesh_t *mesh = nullptr;
    int result = ttf_glyph2mesh(&m_font->glyphs[glyphIndex], &mesh, quality, features);

    if (result != TTF_DONE) {
        m_lastError = errorString(result);
        return nullptr;
    }
    return mesh;
}

ttf_mesh3d_t *FontManager::glyphToMesh3D(int glyphIndex, uint8_t quality,
                                          int features, float depth)
{
    if (!m_font || glyphIndex < 0 || glyphIndex >= m_font->nglyphs)
        return nullptr;

    ttf_mesh3d_t *mesh = nullptr;
    int result = ttf_glyph2mesh3d(&m_font->glyphs[glyphIndex], &mesh, quality, features, depth);

    if (result != TTF_DONE) {
        m_lastError = errorString(result);
        return nullptr;
    }
    return mesh;
}

char *FontManager::glyphToSvg(int glyphIndex, float xscale, float yscale)
{
    if (!m_font || glyphIndex < 0 || glyphIndex >= m_font->nglyphs)
        return nullptr;

    return ttf_glyph2svgpath(&m_font->glyphs[glyphIndex], xscale, yscale);
}

QString FontManager::errorString(int code)
{
    switch (code) {
    case TTF_DONE:           return QStringLiteral("Success");
    case TTF_ERR_NOMEM:      return QStringLiteral("Out of memory");
    case TTF_ERR_SIZE:       return QStringLiteral("File too large (over 32 MB)");
    case TTF_ERR_OPEN:       return QStringLiteral("Cannot open file");
    case TTF_ERR_VER:        return QStringLiteral("Unsupported font version");
    case TTF_ERR_FMT:        return QStringLiteral("Invalid font file structure");
    case TTF_ERR_NOTAB:      return QStringLiteral("Missing required tables");
    case TTF_ERR_CSUM:       return QStringLiteral("Checksum mismatch");
    case TTF_ERR_UTAB:       return QStringLiteral("Unsupported table format");
    case TTF_ERR_MESHER:     return QStringLiteral("Triangulation failed");
    case TTF_ERR_NO_OUTLINE: return QStringLiteral("Glyph has no outline");
    case TTF_ERR_WRITING:    return QStringLiteral("File write error");
    default:                 return QStringLiteral("Unknown error (%1)").arg(code);
    }
}
