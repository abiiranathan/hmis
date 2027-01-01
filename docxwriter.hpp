#ifndef DOCXWRITER_HPP
#define DOCXWRITER_HPP

#include <QByteArray>
#include <QList>
#include <QString>
#include <QVector>

// Builds WordprocessingML body content and wraps it in a document.
class WordDocument {
  public:
    explicit WordDocument(bool landscape = false);

    void addXml(const QString& xml);
    void addParagraph(const QString& text, bool center = false, bool bold = false,
                      bool underline = false, int halfPoints = 20, bool superscript = false,
                      int spacingAfter = 120);
    void addEmptyParagraph();
    void addTable(const QVector<int>& widths, const QString& rowsXml);
    [[nodiscard]] QString toXml() const;

    [[nodiscard]] int contentWidth() const { return m_contentWidth; }
    [[nodiscard]] QVector<int> fitWidths(const QVector<int>& widths) const;
    static QVector<int> fitWidths(const QVector<int>& widths, int maxWidth);

    static QString paragraphXml(const QString& text, bool center = false, bool bold = false,
                                bool underline = false, int halfPoints = 20,
                                bool superscript = false, int spacingAfter = 120);
    static QString cellXml(const QString& text, int widthTwips, int gridSpan = 1,
                           bool center = false, bool bold = false, int halfPoints = 20,
                           bool shadeHeader = false, const QString& vMerge = QString());
    static QString tableXml(const QVector<int>& widths, const QString& rowsXml);

  private:
    static constexpr int kPortraitContentWidth = 9360;
    static constexpr int kLandscapeContentWidth = 15542;

    static QString escapeXml(QString text);
    static QString runXml(const QString& text, bool bold, bool underline, int halfPoints,
                          bool superscript);

    bool m_landscape = false;
    int m_contentWidth = kPortraitContentWidth;
    QString m_body;
};

// Builds and writes a self-contained .docx package.
class DocxPackage {
  public:
    explicit DocxPackage(const QString& documentXml);

    bool save(const QString& filePath, QString* errorMessage = nullptr) const;

  private:
    struct Entry {
        QByteArray name;
        QByteArray data;
    };

    static QByteArray contentTypesXml();
    static QByteArray rootRelsXml();
    static QByteArray documentRelsXml();
    static QByteArray stylesXml();

    QList<Entry> m_entries;
};

#endif  // DOCXWRITER_HPP
