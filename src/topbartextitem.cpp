// SPDX-FileCopyrightText: 2026 deepin-topbar contributors
// SPDX-License-Identifier: MIT

#include "topbartextitem.h"

#include <QFontMetricsF>
#include <QPainter>
#include <QRectF>
#include <QtMath>

TopbarTextItem::TopbarTextItem(QQuickItem *parent)
    : QQuickPaintedItem(parent)
{
    setRenderTarget(QQuickPaintedItem::Image);
    setOpaquePainting(false);
    setAntialiasing(true);
}

void TopbarTextItem::setText(const QString &value)
{
    if (m_text == value)
        return;
    m_text = value;
    updateMetrics();
    Q_EMIT textChanged();
}

void TopbarTextItem::setColor(const QColor &value)
{
    if (m_color == value)
        return;
    m_color = value;
    update();
    Q_EMIT colorChanged();
}

void TopbarTextItem::setFontFamily(const QString &value)
{
    if (m_fontFamily == value)
        return;
    m_fontFamily = value;
    updateMetrics();
    Q_EMIT fontFamilyChanged();
}

void TopbarTextItem::setPixelSize(qreal value)
{
    if (qFuzzyCompare(m_pixelSize, value))
        return;
    m_pixelSize = value;
    updateMetrics();
    Q_EMIT pixelSizeChanged();
}

void TopbarTextItem::setFontWeight(int value)
{
    if (m_fontWeight == value)
        return;
    m_fontWeight = value;
    updateMetrics();
    Q_EMIT fontWeightChanged();
}

void TopbarTextItem::setMaximumWidth(qreal value)
{
    value = qMax<qreal>(0.0, value);
    if (qFuzzyCompare(m_maximumWidth, value))
        return;
    m_maximumWidth = value;
    updateMetrics();
    Q_EMIT maximumWidthChanged();
}

void TopbarTextItem::setShadowColor(const QColor &value)
{
    if (m_shadowColor == value)
        return;
    m_shadowColor = value;
    update();
    Q_EMIT shadowColorChanged();
}

void TopbarTextItem::setShadowOpacity(qreal value)
{
    value = qBound<qreal>(0.0, value, 1.0);
    if (qFuzzyCompare(m_shadowOpacity, value))
        return;
    m_shadowOpacity = value;
    updateMetrics();
    Q_EMIT shadowOpacityChanged();
}

void TopbarTextItem::setShadowOffset(qreal value)
{
    value = qMax<qreal>(0.0, value);
    if (qFuzzyCompare(m_shadowOffset, value))
        return;
    m_shadowOffset = value;
    updateMetrics();
    Q_EMIT shadowOffsetChanged();
}

QFont TopbarTextItem::buildFont() const
{
    QFont font(m_fontFamily);
    font.setPixelSize(qBound(1, qRound(m_pixelSize), 512));
    font.setWeight(QFont::Weight(qBound(1, m_fontWeight, 1000)));
    font.setHintingPreference(QFont::PreferDefaultHinting);
    font.setStyleStrategy(QFont::StyleStrategy(QFont::NoSubpixelAntialias
                                               | QFont::PreferAntialias));
    return font;
}

void TopbarTextItem::updateMetrics()
{
    const QFontMetricsF metrics(buildFont());
    qreal textWidth = metrics.horizontalAdvance(m_text);
    if (m_maximumWidth > 0.0)
        textWidth = qMin(textWidth, m_maximumWidth);
    setImplicitWidth(textWidth);
    qreal height = metrics.height();
    if (m_shadowOpacity > 0.01 && m_shadowOffset > 0.0)
        height += m_shadowOffset;
    setImplicitHeight(height);
    update();
}

void TopbarTextItem::paint(QPainter *painter)
{
    painter->save();
    painter->setCompositionMode(QPainter::CompositionMode_Source);
    painter->fillRect(QRectF(0, 0, width(), height()), Qt::transparent);
    painter->setCompositionMode(QPainter::CompositionMode_SourceOver);
    if (m_text.isEmpty()) {
        painter->restore();
        return;
    }

    painter->setRenderHint(QPainter::TextAntialiasing, true);
    painter->setRenderHint(QPainter::Antialiasing, true);
    const QFont font = buildFont();
    painter->setFont(font);

    QString shownText = m_text;
    if (m_maximumWidth > 0.0)
        shownText = QFontMetricsF(font).elidedText(m_text, Qt::ElideRight, m_maximumWidth);

    const qreal shadowLift = (m_shadowOpacity > 0.01 && m_shadowOffset > 0.0)
            ? m_shadowOffset : 0.0;
    const QRectF textRect(0.0, 0.0, width(), height() - shadowLift);

    if (shadowLift > 0.0) {
        QColor shadow = m_shadowColor;
        shadow.setAlphaF(qBound<qreal>(0.0, shadow.alphaF() * m_shadowOpacity, 1.0));
        painter->setPen(shadow);
        painter->drawText(textRect.translated(0.0, shadowLift),
                          Qt::AlignLeft | Qt::AlignVCenter, shownText);
    }

    painter->setPen(m_color);
    painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, shownText);
    painter->restore();
}
