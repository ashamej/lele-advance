#pragma once

#include <QColor>
#include <QSlider>

class ClickableBarSlider : public QSlider {
    Q_OBJECT
public:
    explicit ClickableBarSlider(Qt::Orientation orientation = Qt::Horizontal, QWidget *parent = nullptr);

    void setTrackColors(const QColor &trackBg, const QColor &fill, const QColor &knob, const QColor &border);

signals:
    void seekRequested(int value);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    int valueFromPos(const QPoint &pos) const;

    QColor m_trackBg = QColor(230, 224, 214);
    QColor m_fill = QColor(255, 93, 93);
    QColor m_knob = QColor(255, 255, 255);
    QColor m_border = QColor(30, 27, 36);
    bool m_dragging = false;
};
