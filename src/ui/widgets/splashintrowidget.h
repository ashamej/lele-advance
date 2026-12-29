#pragma once

#include <QVariantAnimation>
#include <QWidget>

class SplashIntroWidget : public QWidget {
    Q_OBJECT
public:
    explicit SplashIntroWidget(QWidget *parent = nullptr);

    void start(int durationMs = 2600);
    void skip();
    void renderAtProgress(qreal progress); // For automated screenshot verification

signals:
    void finished();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    QVariantAnimation *m_anim = nullptr;
    qreal m_progress = 0.0;
    bool m_finished = false;
};
