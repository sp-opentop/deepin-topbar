// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#pragma once

#include <QColor>
#include <QFont>
#include <QQuickPaintedItem>
#include <QString>

class QPainter;

// Rasterizes compact UI text with QPainter (the same hinted grayscale path a
// QLabel uses) instead of Qt Quick's subpixel-antialiased glyph atlas. This
// keeps the clock as crisp as the Dock and free of RGB fringes.
class TopbarTextItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged FINAL)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged FINAL)
    Q_PROPERTY(QString fontFamily READ fontFamily WRITE setFontFamily NOTIFY fontFamilyChanged FINAL)
    Q_PROPERTY(qreal pixelSize READ pixelSize WRITE setPixelSize NOTIFY pixelSizeChanged FINAL)
    Q_PROPERTY(int fontWeight READ fontWeight WRITE setFontWeight NOTIFY fontWeightChanged FINAL)
    Q_PROPERTY(qreal maximumWidth READ maximumWidth WRITE setMaximumWidth NOTIFY maximumWidthChanged FINAL)
    Q_PROPERTY(QColor shadowColor READ shadowColor WRITE setShadowColor NOTIFY shadowColorChanged FINAL)
    Q_PROPERTY(qreal shadowOpacity READ shadowOpacity WRITE setShadowOpacity NOTIFY shadowOpacityChanged FINAL)
    Q_PROPERTY(qreal shadowOffset READ shadowOffset WRITE setShadowOffset NOTIFY shadowOffsetChanged FINAL)

public:
    explicit TopbarTextItem(QQuickItem *parent = nullptr);

    QString text() const { return m_text; }
    QColor color() const { return m_color; }
    QString fontFamily() const { return m_fontFamily; }
    qreal pixelSize() const { return m_pixelSize; }
    int fontWeight() const { return m_fontWeight; }
    qreal maximumWidth() const { return m_maximumWidth; }
    QColor shadowColor() const { return m_shadowColor; }
    qreal shadowOpacity() const { return m_shadowOpacity; }
    qreal shadowOffset() const { return m_shadowOffset; }

    void setText(const QString &value);
    void setColor(const QColor &value);
    void setFontFamily(const QString &value);
    void setPixelSize(qreal value);
    void setFontWeight(int value);
    void setMaximumWidth(qreal value);
    void setShadowColor(const QColor &value);
    void setShadowOpacity(qreal value);
    void setShadowOffset(qreal value);

    void paint(QPainter *painter) override;

signals:
    void textChanged();
    void colorChanged();
    void fontFamilyChanged();
    void pixelSizeChanged();
    void fontWeightChanged();
    void maximumWidthChanged();
    void shadowColorChanged();
    void shadowOpacityChanged();
    void shadowOffsetChanged();

private:
    QFont buildFont() const;
    void updateMetrics();

    QString m_text;
    QColor m_color = QColor(Qt::white);
    QString m_fontFamily = QStringLiteral("Noto Sans CJK SC");
    qreal m_pixelSize = 14.0;
    int m_fontWeight = QFont::Normal;
    qreal m_maximumWidth = 0.0;
    QColor m_shadowColor = QColor(Qt::black);
    qreal m_shadowOpacity = 0.0;
    qreal m_shadowOffset = 0.0;
};
