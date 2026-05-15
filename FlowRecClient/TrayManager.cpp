#include "TrayManager.h"

#include <QAction>
#include <QCoreApplication>
#include <QDebug>

TrayManager *TrayManager::create(QQmlEngine *engine, QJSEngine *scriptEngine)
{
    Q_UNUSED(engine)
    Q_UNUSED(scriptEngine)
    return new TrayManager();
}

TrayManager::TrayManager(QObject *parent)
    : QObject(parent)
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        qWarning() << "[TrayManager] System tray is NOT available on this platform.";
    }

    // qt_add_qml_module places RESOURCES under :/qt/qml/<URI>/
    m_iconNormal    = QIcon(QStringLiteral(":/qt/qml/FlowRecClient/resources/record_normal.png"));
    m_iconRecording = QIcon(QStringLiteral(":/qt/qml/FlowRecClient/resources/recording.png"));
    m_iconPaused    = QIcon(QStringLiteral(":/qt/qml/FlowRecClient/resources/record_pause.png"));

    if (m_iconNormal.isNull())
        qWarning() << "[TrayManager] record_normal.png icon failed to load!";
    if (m_iconRecording.isNull())
        qWarning() << "[TrayManager] recording.png icon failed to load!";
    if (m_iconPaused.isNull())
        qWarning() << "[TrayManager] record_pause.png icon failed to load!";

    m_tray = new QSystemTrayIcon(m_iconNormal, this);
    m_tray->setToolTip(QStringLiteral("FlowRec"));
    m_menu = new QMenu;

    connect(m_tray, &QSystemTrayIcon::activated,
            this, &TrayManager::onActivated);

    rebuildMenu(0);
    qDebug() << "[TrayManager] Initialized. SystemTrayAvailable:" << QSystemTrayIcon::isSystemTrayAvailable();
}

TrayManager::~TrayManager()
{
    delete m_menu;
}

void TrayManager::show()
{
    m_tray->show();
}

void TrayManager::hide()
{
    m_tray->hide();
}

void TrayManager::setRecordingState(int state)
{
    m_state = state;
    switch (state) {
    case 1:
        m_tray->setIcon(m_iconRecording);
        m_tray->setToolTip(QStringLiteral("FlowRec - Recording"));
        break;
    case 2:
        m_tray->setIcon(m_iconPaused);
        m_tray->setToolTip(QStringLiteral("FlowRec - Paused"));
        break;
    default:
        m_tray->setIcon(m_iconNormal);
        m_tray->setToolTip(QStringLiteral("FlowRec"));
        break;
    }
    rebuildMenu(state);
}

void TrayManager::onActivated(QSystemTrayIcon::ActivationReason reason)
{
    if (reason == QSystemTrayIcon::DoubleClick
        || reason == QSystemTrayIcon::Trigger) {
        emit showWindowRequested();
    }
}

void TrayManager::rebuildMenu(int state)
{
    m_menu->clear();

    auto *showAct = m_menu->addAction(tr("Show Window"));
    connect(showAct, &QAction::triggered, this, &TrayManager::showWindowRequested);

    m_menu->addSeparator();

    if (state == 0) {
        auto *startAct = m_menu->addAction(tr("Start Recording"));
        connect(startAct, &QAction::triggered, this, &TrayManager::startRequested);
    } else if (state == 1) {
        auto *pauseAct = m_menu->addAction(tr("Pause Recording"));
        connect(pauseAct, &QAction::triggered, this, &TrayManager::pauseRequested);
        auto *stopAct = m_menu->addAction(tr("Stop Recording"));
        connect(stopAct, &QAction::triggered, this, &TrayManager::stopRequested);
    } else if (state == 2) {
        auto *resumeAct = m_menu->addAction(tr("Resume Recording"));
        connect(resumeAct, &QAction::triggered, this, &TrayManager::pauseRequested);
        auto *stopAct = m_menu->addAction(tr("Stop Recording"));
        connect(stopAct, &QAction::triggered, this, &TrayManager::stopRequested);
    }

    m_menu->addSeparator();

    auto *quitAct = m_menu->addAction(tr("Quit"));
    connect(quitAct, &QAction::triggered, this, &TrayManager::quitRequested);

    m_tray->setContextMenu(m_menu);
}
