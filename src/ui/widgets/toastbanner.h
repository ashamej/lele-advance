#pragma once

#include <QLabel>
#include <QTimer>
#include <QWidget>

class ToastBanner : public QWidget {
    Q_OBJECT
public:
    explicit ToastBanner(QWidget *parent = nullptr);

    void showMessage(const QString &text, bool isError = false, int durationMs = 2800);
    void reposition();

private:
    QLabel *m_label = nullptr;
    QTimer *m_timer = nullptr;
};
