#include <interface.h>
#include <QTimer>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

TimedInterface::TimedInterface()
{
    timer = new QTimer(this);
    timer->setSingleShot(true);
    timer->setInterval(500);
    connect(timer, &QTimer::timeout, this, &TimedInterface::emitAlarmTriggers);
    alarm_triggers_changed_connect(this, SLOT(handleAlarmTriggersChanged(Maemo::Timed::Event::Triggers)));
    QDBusPendingCallWatcher *watcher = new QDBusPendingCallWatcher(get_alarm_triggers_async(), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher]() {
        QDBusPendingReply<Maemo::Timed::Event::Triggers> reply = *watcher;
        watcher->deleteLater();
        if (reply.isError()) {
            qWarning() << "Nemo.Alarms: Timed triggers query failed:" << reply.error();
        } else if (!triggerMapReceived) {
            handleAlarmTriggersChanged(reply.value());
        }
    });
}

void TimedInterface::handleAlarmTriggersChanged(Maemo::Timed::Event::Triggers map)
{
    triggerMapReceived = true;
    triggerMap = map;

    // Delay forwarding changed triggers, timed may emit alarm_triggers_changed
    // signals in rapid succession
    timer->start();
}

void TimedInterface::emitAlarmTriggers()
{
    emit alarmTriggersChanged(triggerMap);
}

TimedInterface *TimedInterface::instance()
{
    static TimedInterface *timed = nullptr;
    if (!timed)
        timed = new TimedInterface;
    return timed;
}
