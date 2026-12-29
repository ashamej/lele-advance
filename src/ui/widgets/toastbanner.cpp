#include "ui/widgets/toastbanner.h"
#include "ui/theme/thememanager.h"

#include <QHBoxLayout>

ToastBanner::ToastBanner(QWidget *parent)
    : QWidget(parent)
    , m_label(new QLabel(this))
    , m_timer(new QTimer(this))
{
    setAttribute(Qt::WA_StyledBackground, true);
    auto *lay = new QHBoxLayout(this);
    lay->setContentsMargins(16, 10, 16, 10);
    lay->addWidget(m_label);
    m_label->setWordWrap(false);
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &QWidget::hide);
    hide();
}

void ToastBanner::showMessage(const QString &text, bool isError, int durationMs)
{
    const StylePalette &p = ThemeManager::instance().palette();
    const QString bg = isError ? QStringLiteral("#B42318") : p.textHex;
    setStyleSheet(QStringLiteral(
        "QWidget { background-color: %1; border-radius: %2px; border: 1px solid %3; }"
        "QLabel { color: #FFFFFF; font-weight: 600; font-size: 12px; }")
                      .arg(bg, QString::number(p.radiusButton), p.borderHex));
    m_label->setText(text);
    adjustSize();
    reposition();
    raise();
    show();
    m_timer->start(durationMs);
}

void ToastBanner::reposition()
{
    if (!parentWidget()) {
        return;
    }
    const int pw = parentWidget()->width();
    const int x = (pw - width()) / 2;
    const int y = 78;
    move(qMax(16, x), y);
}
