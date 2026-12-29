#include "ui/dialogs/dbsettingsdialog.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QVBoxLayout>

DbSettingsDialog::DbSettingsDialog(DatabaseManager *db, QWidget *parent)
    : QDialog(parent)
    , m_db(db)
{
    setWindowTitle(QStringLiteral("数据库持久化设置（SQLite / MySQL）"));
    setModal(true);
    setFixedWidth(460);

    const DbConfig cfg = m_db ? m_db->loadDbConfig() : DbConfig{};

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 18, 20, 18);
    root->setSpacing(12);

    auto *info = new QLabel(
        QStringLiteral("当前运行驱动：%1\n存储位置：%2")
            .arg(m_db ? m_db->activeDriver() : QStringLiteral("QSQLITE"),
                 m_db ? m_db->activeDatabasePath() : QString()),
        this);
    info->setWordWrap(true);
    info->setStyleSheet(QStringLiteral("font-size: 12px; color: #52525B;"));
    root->addWidget(info);

    auto *form = new QFormLayout();
    form->setSpacing(10);

    m_driverCombo = new QComboBox(this);
    m_driverCombo->addItem(QStringLiteral("SQLite 本地嵌入式（默认零配置）"), QStringLiteral("QSQLITE"));
    m_driverCombo->addItem(QStringLiteral("MySQL 关系型数据库（可选）"), QStringLiteral("QMYSQL"));
    m_driverCombo->setCurrentIndex(cfg.isMySql() ? 1 : 0);
    form->addRow(QStringLiteral("存储引擎"), m_driverCombo);

    m_hostEdit = new QLineEdit(cfg.mysqlHost, this);
    form->addRow(QStringLiteral("MySQL 主机"), m_hostEdit);

    m_portSpin = new QSpinBox(this);
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(cfg.mysqlPort);
    form->addRow(QStringLiteral("端口"), m_portSpin);

    m_dbNameEdit = new QLineEdit(cfg.mysqlDatabase, this);
    form->addRow(QStringLiteral("数据库名"), m_dbNameEdit);

    m_userEdit = new QLineEdit(cfg.mysqlUser, this);
    form->addRow(QStringLiteral("用户名"), m_userEdit);

    m_passEdit = new QLineEdit(cfg.mysqlPassword, this);
    m_passEdit->setEchoMode(QLineEdit::Password);
    form->addRow(QStringLiteral("密码"), m_passEdit);

    root->addLayout(form);

    m_statusLbl = new QLabel(QStringLiteral("提示：若 MySQL 不可用或未安装驱动，启动时自动回退至 SQLite 离线模式。"), this);
    m_statusLbl->setWordWrap(true);
    m_statusLbl->setStyleSheet(QStringLiteral("font-size: 12px; color: #52525B;"));
    root->addWidget(m_statusLbl);

    auto *btnRow = new QHBoxLayout();
    auto *testBtn = new QPushButton(QStringLiteral("测试 MySQL 连接"), this);
    auto *cancelBtn = new QPushButton(QStringLiteral("关闭"), this);
    auto *saveBtn = new QPushButton(QStringLiteral("保存配置"), this);
    saveBtn->setObjectName(QStringLiteral("PrimaryButton"));
    btnRow->addWidget(testBtn);
    btnRow->addStretch();
    btnRow->addWidget(cancelBtn);
    btnRow->addWidget(saveBtn);
    root->addLayout(btnRow);

    connect(m_driverCombo, &QComboBox::currentIndexChanged, this, &DbSettingsDialog::updateMySqlFieldsEnabled);
    connect(testBtn, &QPushButton::clicked, this, &DbSettingsDialog::onTestConnection);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(saveBtn, &QPushButton::clicked, this, &DbSettingsDialog::onSave);
    updateMySqlFieldsEnabled();
}

void DbSettingsDialog::updateMySqlFieldsEnabled()
{
    const bool isMysql = m_driverCombo->currentData().toString() == QLatin1String("QMYSQL");
    m_hostEdit->setEnabled(isMysql);
    m_portSpin->setEnabled(isMysql);
    m_dbNameEdit->setEnabled(isMysql);
    m_userEdit->setEnabled(isMysql);
    m_passEdit->setEnabled(isMysql);
}

DbConfig DbSettingsDialog::currentFormConfig() const
{
    DbConfig cfg = m_db ? m_db->loadDbConfig() : DbConfig{};
    cfg.driver = m_driverCombo->currentData().toString();
    cfg.mysqlHost = m_hostEdit->text().trimmed();
    cfg.mysqlPort = m_portSpin->value();
    cfg.mysqlDatabase = m_dbNameEdit->text().trimmed();
    cfg.mysqlUser = m_userEdit->text().trimmed();
    cfg.mysqlPassword = m_passEdit->text();
    cfg.connectTimeoutSec = 3;
    return cfg;
}

void DbSettingsDialog::onTestConnection()
{
    QString err;
    const DbConfig cfg = currentFormConfig();
    if (DatabaseManager::testMySqlConnection(cfg, err)) {
        m_statusLbl->setText(QStringLiteral("MySQL 连接成功！保存配置后重启生效。"));
        m_statusLbl->setStyleSheet(QStringLiteral("font-size: 12px; color: #0F766E; font-weight: 600;"));
    } else {
        m_statusLbl->setText(err);
        m_statusLbl->setStyleSheet(QStringLiteral("font-size: 12px; color: #B42318;"));
    }
}

void DbSettingsDialog::onSave()
{
    if (m_db) {
        m_db->saveDbConfig(currentFormConfig());
    }
    accept();
}
