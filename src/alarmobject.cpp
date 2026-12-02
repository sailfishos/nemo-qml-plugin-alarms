/*
 * Copyright (C) 2012 Jolla Ltd.
 * Contact: John Brooks <john.brooks@jollamobile.com>
 *
 * You may use this file under the terms of the BSD license as follows:
 *
 * "Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *   * Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 *   * Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in
 *     the documentation and/or other materials provided with the
 *     distribution.
 *   * Neither the name of Nemo Mobile nor the names of its contributors
 *     may be used to endorse or promote products derived from this
 *     software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
 * "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
 * LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
 * A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
 * OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE."
 */

#include "alarmobject.h"
#include "interface.h"

#include <QDBusPendingReply>
#include <QDebug>

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <timed-qt6/event>
#include <timed-qt6/exception>
#else
#include <timed-qt5/event>
#include <timed-qt5/exception>
#endif

static QString clockPreviewTimes(int hour, int minute, const QString &daysOfWeek,
                                 const QDateTime &now)
{
    const QString weekdays = QStringLiteral("mtwTfsS");
    for (int day = 0; day <= 7; ++day) {
        const QDateTime trigger(now.date().addDays(day), QTime(hour, minute));
        if (trigger <= now || (!daysOfWeek.isEmpty()
                && !daysOfWeek.contains(weekdays[trigger.date().dayOfWeek() - 1])))
            continue;

        const qint64 seconds = now.secsTo(trigger);
        if (seconds <= 5 * 60)
            return QString::number(seconds + 1);
        return QStringLiteral("%1,%2").arg(qMin<qint64>(3600, seconds / 2))
                .arg(qMin<qint64>(600, seconds / 10));
    }
    return QString();
}

/*!
 *  \qmlproperty string Alarm::title
 *
 *  User-specified title of the alarm. May be empty.
 */

/*!
 *  \qmlproperty int Alarm::hour
 *  Hour component of the alarm time
 *
 *  An alarm will trigger when the device time is next at the specified
 *  hour, minute and second, after being enabled. Alarm time is independent of
 *  timezones.
 */

/*!
 *  \qmlproperty int Alarm::minute
 *  Minute component of the alarm time
 *
 *  An alarm will trigger when the device time is next at the specified
 *  hour, minute and second, after being enabled. Alarm time is independent of
 *  timezones.
 */

/*!
 *  \qmlproperty int Alarm::second
 *  Second component of the alarm time in a countdown alarm
 *
 *  An countdown alarm will trigger when the device time is next at the specified
 *  hour, minute and second, after being enabled. Alarm time is independent of
 *  timezones.
 *
 *  \sa countdown
 */

/*!
 *  \qmlproperty string Alarm::daysOfWeek
 *  List of weekdays when the alarm will be repeated
 *
 *  String containing the characters 'mtwTfsS' representing Monday through Sunday.
 *  If non-empty, the alarm will only trigger on these days, and will repeat until
 *  disabled.
 *
 *  By default (when this property is empty), alarms are single-shot: they trigger
 *  at the specified time in the next day, and then are disabled and won't trigger
 *  again unless enabled again.
 */

/*!
 *  \qmlproperty bool Alarm::enabled
 *
 *  True to enable and schedule the alarm, false when the alarm should not be active.
 */

/*!
 *  \qmlproperty int Alarm::id
 *
 *  Internal identifier for the alarm. May change after modifications are saved.
 *  0 is an invalid ID, used for unsaved alarms.
 */

/*!
 *  \qmlproperty datetime Alarm::createdDate
 *
 *  Date when the alarm was first created
 */

/*!
 *  \qmlproperty bool Alarm::countdown
 *
 *  True to make the alarm a countdown alarm, which will trigger after
 *  \a hour hours and \a min minutes.
 *
 *  \sa triggerTime
 *  \sa elapsed
 *  \sa reset
 */

/*!
 *  \qmlproperty bool Alarm::triggerTime
 *
 *  Indicates the trigger time in seconds since Unix epoch. Valid only for
 *  countdown alarms. The remaining time for an countdown alarm can be
 *  calculated \a triggerTime - now - \a elapsed, where now is the current
 *  time expressed as seconds since the Unix epoch.
 *
 *  \sa countdown
 *  \sa elapsed
 */

/*!
 *  \qmlproperty bool Alarm::elapsed
 *
 *  Indicates the elapsed time for a countdown alarm in seconds. Valid only for
 *  countdown alarms. When an alarm is not enabled, then \a elapsed indicates how
 *  long the countdown alarm has been running before it was paused. If an alarm is
 *  running, then \a elapsed indicates how long the countdown alarm has been running
 *  before getting enabled.
 *
 *  The \a elapsed property is not updated in realtime when an alarm is enabled, it
 *  simply indicates how long the alarm has been running in the past. See \a triggerTime
 *  about how to calculate the remaining time of a countdown alarm.
 *
 *  \sa countdown
 *  \sa triggerTime
 */

/*!
  * \qmlproperty string Alarm::calendarEventRecurrenceId
  *
  * Recurrence identifier of a calendar event. Only valid for calendar alarms.
  *
  * \sa type
  */

/*!
  * \qmlproperty string Alarm::autoSnoozeCounter
  *
  * Indicates how many times this alarm has been snoozed as a result of
  * calling AlarmDialog::close(). This property will reset to 0 if
  * the alarm is snoozed or dismissed by AlarmDialog::snooze() or
  * AlarmDialog::dismiss().
  *
  * Can be used together with Alarm::maximalTimeoutSnoozeCount to
  * determine if an alarm will be snoozed or dismissed when calling
  * AlarmDialog::close()
  *
  * \sa AlarmDialog::close()
  * \sa Alarm::maximalTimeoutSnoozeCount
  */

/*!
 *  \qmlsignal Alarm::updated()
 *
 *  Emitted at the beginning of a save operation, indicating that the data is updated.
 *
 *  \sa saved
 */

/*!
 *  \qmlsignal Alarm::saved()
 *
 *  Emitted when changes have been recorded to the backend.
 *
 *  \sa updated
 */

/*!
 *  \qmlsignal Alarm::deleted()
 *
 *  Emitted after a call to deleteAlarm(), indicating that this object should be removed
 *  and no longer used.
 *
 *  \sa deleteAlarm
 */

/*!
 *  \qmlsignal Alarm::saveFailed()
 *
 *  Emitted when changes could not be recorded to the backend.
 *
 *  \sa updated
 */

AlarmObject::AlarmObject(QObject *parent)
    : QObject(parent)
    , m_createdDate(QDateTime::currentDateTime())
{
    connect(TimedInterface::instance(), &TimedInterface::alarmTriggersChanged,
            this, &AlarmObject::nextTriggerChanged);
    connect(this, &AlarmObject::idChanged, this, &AlarmObject::nextTriggerChanged);
}

AlarmObject::AlarmObject(const QMap<QString,QString> &data, QObject *parent)
    : QObject(parent)
    , m_createdDate(QDateTime::currentDateTime())
{
    connect(TimedInterface::instance(), &TimedInterface::alarmTriggersChanged,
            this, &AlarmObject::nextTriggerChanged);
    connect(this, &AlarmObject::idChanged, this, &AlarmObject::nextTriggerChanged);

    for (QMap<QString,QString>::ConstIterator it = data.begin(); it != data.end(); it++) {
        if (it.key() == "TITLE") {
            setTitle(it.value());
        } else if (it.key() == "COOKIE") {
            m_cookie = it.value().toUInt();
        } else if (it.key() == "daysOfWeek") {
            setDaysOfWeek(it.value());
        } else if (it.key() == "createdDate") {
            // Try first to convert date from string, previous versions stored createdDate as a
            // stringified QDateTime, which caused problems whith different locales.
            m_createdDate = QDateTime::fromString(it.value());
            if (!m_createdDate.isValid())
                m_createdDate = QDateTime::fromMSecsSinceEpoch(it.value().toLongLong());
        } else if (it.key() == "elapsed") {
            m_elapsed = it.value().toInt();
        } else if (it.key() == "timeOfDayWithSeconds") { // new format with seconds support
            int value = it.value().toInt();
            m_hour = value / 3600;
            m_minute = (value % 3600) / 60;
            m_second = value % 60;
        } else if (it.key() == "timeOfDay") { // old format
            int value = it.value().toInt();
            m_hour = value / 60;
            m_minute = value % 60;
        } else if (it.key() == "STATE") {
            if (it.value() == "TRANQUIL" || it.value() == "WAITING")
                m_enabled = false;
            else
                m_enabled = true;
        } else if (it.key() == "triggerTime") {
            m_countdown = true;
            m_triggerTime = it.value().toUInt();
        } else if (it.key() == "startDate") {
            m_startDate = QDateTime::fromString(it.value(), Qt::ISODate);
        } else if (it.key() == "endDate") {
            m_endDate = QDateTime::fromString(it.value(), Qt::ISODate);
        } else if (it.key() == "uid") {
            m_uid = it.value();
        } else if (it.key() == "recurrenceId") {
            m_recurrenceId = it.value();
        } else if (it.key() == "timeoutSnoozeCounter") {
            m_timeoutSnoozeCounter = it.value().toUInt();
        } else if (it.key() == "maximalTimeoutSnoozeCounter") {
            m_maximalTimeoutSnoozeCount = it.value().toInt();
        } else if (it.key() == "notebook") {
            m_notebookUid = it.value();
        } else if (it.key() == QLatin1String("phoneNumber")) {
            m_phoneNumber = it.value();
        } else if (it.key() == QLatin1String("type") && it.value() == QLatin1String("reminder")) {
            m_reminder = true;
        }
    }

    if (m_enabled && m_countdown) {
        // Timer is running
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        qint64 now = QDateTime::currentDateTimeUtc().toSecsSinceEpoch();
#else
        uint now = QDateTime::currentDateTimeUtc().toTime_t();
#endif
        m_elapsed = m_triggerTime - now;
    }
}

// Keep QML references valid when another process replaces the timed event.
void AlarmObject::updateFrom(const AlarmObject &alarm)
{
    m_cookie = alarm.m_cookie;
    setTitle(alarm.m_title);
    setHour(alarm.m_hour);
    setMinute(alarm.m_minute);
    setSecond(alarm.m_second);
    setDaysOfWeek(alarm.m_daysOfWeek);
    // The model is already being reset; do not emit updated and insert this
    // object back into it while the snapshot is still being assembled.
    if (m_enabled != alarm.m_enabled) {
        m_enabled = alarm.m_enabled;
        emit enabledChanged();
    }
    setCountdown(alarm.m_countdown);
    setMaximalTimeoutSnoozeCount(alarm.m_maximalTimeoutSnoozeCount);
    m_timeoutSnoozeCounter = alarm.m_timeoutSnoozeCounter;
    if (m_triggerTime != alarm.m_triggerTime) {
        m_triggerTime = alarm.m_triggerTime;
        emit triggerTimeChanged();
    }
    if (m_elapsed != alarm.m_elapsed) {
        m_elapsed = alarm.m_elapsed;
        emit elapsedChanged();
    }
    emit idChanged();
}

void AlarmObject::setTitle(const QString &t)
{
    if (m_title == t)
        return;

    m_title = t;
    emit titleChanged();
}

void AlarmObject::setHour(int hour)
{
    if (m_hour == hour)
        return;

    m_hour = hour;
    emit timeChanged();
}

void AlarmObject::setMinute(int minute)
{
    if (m_minute == minute)
        return;

    m_minute = minute;
    emit timeChanged();
}

void AlarmObject::setSecond(int second)
{
    if (m_second == second)
        return;

    m_second = second;
    emit timeChanged();
}

void AlarmObject::setDaysOfWeek(const QString &in) 
{
    QString str;
    for (int i = 0; i < in.size(); i++) {
        switch (in[i].toLatin1()) {
            case 'm':
            case 't':
            case 'w':
            case 'T':
            case 'f':
            case 's':
            case 'S':
                str += in[i];
                break;
            default:
                qWarning() << Q_FUNC_INFO << "Invalid input string:" << in;
                return;
        }
    }

    m_daysOfWeek = str;
    emit daysOfWeekChanged();
}

void AlarmObject::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
        return;

    m_enabled = enabled;
    emit enabledChanged();
    emit updated();
}

void AlarmObject::setCountdown(bool countdown)
{
    if (m_countdown == countdown)
        return;

    m_countdown = countdown;
    emit countdownChanged();
    emit typeChanged();
}

/*!
  * \qmlproperty string Alarm::type
  *
  * Indicates the type of the alarm, possible values are Alarm::Clock, Alarm::Countdown,
  * and Alarm::Calendar. Calendar alarms are read only, they cannot be added through this
  * plugin, only read.
  *
  * \sa countdown
  */
int AlarmObject::type() const
{
    if (m_reminder)
        return Reminder;
    else if (m_startDate.isValid() && m_endDate.isValid())
        return Calendar;
    else if (m_countdown)
        return Countdown;
    else
        return Clock;
}

/*!
  * \qmlproperty string Alarm::startDate
  *
  * The start date of an calendar event. Only valid for calendar alarms.
  *
  * \sa type
  */
QDateTime AlarmObject::startDate() const
{
    return m_startDate;
}

/*!
  * \qmlproperty string Alarm::endDate
  *
  * The end date of an calendar event. Only valid for calendar alarms.
  *
  * \sa type
  */
QDateTime AlarmObject::endDate() const
{
    return m_endDate;
}

/*!
  * \qmlproperty string Alarm::allDay
  *
  * Indicates if this alarm represents an all day event. Only valid for calendar alarms.
  *
  * \sa type
  */
bool AlarmObject::allDay() const
{
    if (!m_startDate.isValid() || !m_endDate.isValid())
        return false;

    QTime start = m_startDate.time();
    QTime end = m_endDate.time();

    return start.minute() == 0 && start.hour() == 0 && start == end;
}

/*!
  * \qmlproperty string Alarm::calendarUid
  *
  * An unique identifier of a calendar event. Only valid for calendar alarms. Deprecated, use calendarEventUid instead.
  *
  * \sa type
  */
QString AlarmObject::calendarUid() const
{
    return m_uid;
}

/*!
  * \qmlproperty string Alarm::calendarEventUid
  *
  * An unique identifier of a calendar event. Only valid for calendar alarms.
  *
  * \sa type
  */
QString AlarmObject::calendarEventUid() const
{
    return m_uid;
}

/*!
  * \qmlproperty string Alarm::notebookUid
  *
  * An unique identifier of the notebook that a calendar event belongs to. Only valid for
  * calendar alarms.
  *
  * \sa type
  */
QString AlarmObject::notebookUid() const
{
    return m_notebookUid;
}

/*!
  * \qmlproperty string Alarm::calendarEventRecurrenceId
  *
  * Recurrence identifier of a calendar event. Only valid for calendar alarms.
  *
  * \sa type
  */
QString AlarmObject::calendarEventRecurrenceId() const
{
    return m_recurrenceId;
}

/*!
  * \qmlproperty string Alarm::maximalTimeoutSnoozeCount
  *
  * Indicates how many times this alarm should be snoozed as a result of calling
  * AlarmDialog::close(). A value of 0 indicates that calling AlarmDialog::close()
  * will dismiss the alarm. A non-zero value n indicates that the alarm will be snoozed
  * when Alarm::autoSnoozeCounter < n, and dismissed when Alarm::autoSnoozeCounter >= n.
  *
  * Default value is 0.
  *
  * \sa AlarmDialog::close()
  * \sa Alarm::autoSnoozeCounter
  */
int AlarmObject::maximalTimeoutSnoozeCount() const
{
    return m_maximalTimeoutSnoozeCount;
}

void AlarmObject::setMaximalTimeoutSnoozeCount(int count)
{
    if (m_maximalTimeoutSnoozeCount == count)
        return;

    m_maximalTimeoutSnoozeCount = count;
    emit maximalTimeoutSnoozeCountChanged();
}

/*!
 *  \qmlmethod void Alarm::reset()
 *
 *  If the alarm is a countdown alarm, then sets \a elapsed and \a triggerTime to 0.
 *  If the alarm is not a countdown alarm, then does nothing.
 *
 *  \sa countdown
 *  \sa triggerTime
 *  \sa elapsed
 */
void AlarmObject::reset()
{
    if (!m_countdown)
        return;

    m_elapsed = 0;
    m_triggerTime = 0;
    emit elapsedChanged();
    emit triggerTimeChanged();
}

/*!
 *  \qmlmethod void Alarm::save()
 *
 *  Commit changes to the object to the backend. No modifications, including \a enabled,
 *  take effect until this method is called.
 *
 *  \sa updated, saved
 */
void AlarmObject::save()
{
    if (m_saving)
        return;

    try {
        Maemo::Timed::Event ev;
        // Keep the event after it has triggered
        ev.setKeepAliveFlag();
        // Trigger the voland alarm/reminder dialog
        ev.setReminderFlag();
        if (!m_title.isEmpty())
            ev.setAttribute(QLatin1String("TITLE"), m_title);

        ev.setAttribute(QLatin1String("timeOfDayWithSeconds"),
                        QString::number(m_hour * 3600 + m_minute * 60 + m_second));

        ev.setAttribute(QLatin1String("APPLICATION"), QLatin1String("nemoalarms"));
        ev.setAttribute(QLatin1String("createdDate"), QString::number(m_createdDate.toMSecsSinceEpoch()));
        ev.setAlarmFlag();

        if (!m_countdown) {
            ev.setBootFlag();
            ev.setMaximalTimeoutSnoozeCounter(m_maximalTimeoutSnoozeCount);

            if (!m_daysOfWeek.isEmpty())
                ev.setAttribute(QLatin1String("daysOfWeek"), m_daysOfWeek);

            if (m_enabled) {
                Maemo::Timed::Event::Recurrence rec = ev.addRecurrence();

                rec.addHour(m_hour);
                rec.addMinute(m_minute);
                rec.everyDayOfMonth();
                rec.everyMonth();

                // Single-shot alarms are done with a recurrence and the single-shot
                // flag, which removes recurrence information after the first trigger.
                if (m_daysOfWeek.isEmpty()) {
                    rec.everyDayOfWeek();
                    ev.setSingleShotFlag();
                }

                // Map characters to numeric weekdays used by libtimed
                QString weekdayMap(QLatin1String("SmtwTfs"));
                for (int i = 0; i < m_daysOfWeek.size(); i++) {
                    int day = weekdayMap.indexOf(m_daysOfWeek[i]);
                    if (day >= 0)
                        rec.addDayOfWeek(day);
                }
            }
            ev.setAttribute(QLatin1String("type"), QLatin1String("clock"));
            ev.setAttribute(QLatin1String("previewTimes"),
                            clockPreviewTimes(m_hour, m_minute, m_daysOfWeek, QDateTime::currentDateTime()));
        } else {
            uint duration = m_hour * 3600 + m_minute * 60 + m_second;
            QDateTime now = QDateTime::currentDateTimeUtc();
            if (m_enabled) {
                QDateTime triggerDateTime = now.addSecs(duration - m_elapsed);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
                m_triggerTime = triggerDateTime.toSecsSinceEpoch();
                ev.setTicker(triggerDateTime.toSecsSinceEpoch());
#else
                m_triggerTime = triggerDateTime.toTime_t();
                ev.setTicker(triggerDateTime.toTime_t());
#endif
            } else {
                if (m_triggerTime > 0) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
                    m_elapsed = (duration - (m_triggerTime - now.toSecsSinceEpoch()));
#else
                    m_elapsed = (duration - (m_triggerTime - now.toTime_t()));
#endif
                    m_triggerTime = 0;
                } else {
                    m_elapsed = 0;
                }
                emit elapsedChanged();
                ev.setAttribute(QLatin1String("elapsed"), QString::number(m_elapsed));
            }
            emit triggerTimeChanged();
            ev.setAttribute(QLatin1String("triggerTime"), QString::number(m_triggerTime));
            ev.setAttribute(QLatin1String("type"), QLatin1String("countdown"));
        }

        m_saving = true;
        QDBusPendingCallWatcher *w;
        if (m_cookie)
            w = new QDBusPendingCallWatcher(TimedInterface::instance()->replace_event_async(ev, m_cookie), this);
        else
            w = new QDBusPendingCallWatcher(TimedInterface::instance()->add_event_async(ev), this);
        connect(w, &QDBusPendingCallWatcher::finished, this, &AlarmObject::saveReply);

        // Emit the updated signal immediately to update UI
        emit updated();
    } catch (Maemo::Timed::Exception &e) {
        qWarning() << "Nemo.Alarms: Cannot sync alarm to timed:" << e.what();
        emit saveFailed();
    }
}

/*!
 *  \qmlproperty date Alarm::nextTrigger
 *
 *  The actual next occurrence reported by timed, including snoozes and skipped
 *  recurrences. Invalid when no occurrence is scheduled or not yet available.
 */
QDateTime AlarmObject::nextTrigger() const
{
    const quint32 trigger = TimedInterface::instance()->nextTrigger(m_cookie);
    return trigger ? QDateTime::fromMSecsSinceEpoch(qint64(trigger) * 1000) : QDateTime();
}

void AlarmObject::saveReply(QDBusPendingCallWatcher *w)
{
    QDBusPendingReply<uint> reply = *w;
    w->deleteLater();

    m_saving = false;
    if (reply.isError() || !reply.value()) {
        qWarning() << "Nemo.Alarms: Cannot sync alarm to timed:" << reply.error();
        emit saveFailed();
        return;
    }

    m_cookie = reply.value();
    emit idChanged();
    emit saved();
}

/*!
 *  \qmlmethod void Alarm::deleteAlarm()
 *
 *  Remove this alarm from the backend.
 */
void AlarmObject::deleteAlarm()
{
    if (!m_cookie) {
        emit deleted();
        return;
    }

    QDBusPendingCall re = TimedInterface::instance()->cancel_async(m_cookie);
    QDBusPendingCallWatcher *watcher = new QDBusPendingCallWatcher(re, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, &AlarmObject::deleteReply);

    emit deleted();
    m_cookie = 0;
    emit idChanged();
}

void AlarmObject::deleteReply(QDBusPendingCallWatcher *w)
{
    QDBusPendingReply<bool> reply = *w;
    w->deleteLater();

    if (reply.isError())
        qWarning() << "Nemo.Alarms: Cannot delete alarm from timed:" << reply.error();
}

