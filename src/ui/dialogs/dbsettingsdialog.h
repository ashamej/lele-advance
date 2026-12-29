#pragma once

#include "core/storage/databasemanager.h"

#include <QComboBox>
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>

class DbSettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit DbSettingsDialog(DatabaseManager *db, QWidget *parent = nullptr);

private:
    void onTestConnection();
    void onSave();
    void updateMySqlFieldsEnabled();
    DbConfig currentFormConfig() const;

    DatabaseManager *m_db = nullptr;
    QComboBox *m_driverCombo = nullptr;
    QLineEdit *m_hostEdit = nullptr;
    QSpinBox *m_portSpin = nullptr;
    QLineEdit *m_dbNameEdit = nullptr;
    QLineEdit *m_userEdit = nullptr;
    QLineEdit *m_passEdit = nullptr;
    QLabel *m_statusLbl = nullptr;
};
