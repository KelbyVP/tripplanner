#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

// Brief 20 K1, K25, K26. In Town ViewModel for the place window overlay.
// QML binds InTown.* exclusively; at-rest copy is "No plan for this place yet."
class InTownViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(InTown)
    QML_SINGLETON

    Q_PROPERTY(QString emptyLine READ emptyLine CONSTANT)
    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(QString placeName READ placeName NOTIFY placeNameChanged)
    Q_PROPERTY(QString ashoreNumeral READ ashoreNumeral NOTIFY ashoreNumeralChanged)
    Q_PROPERTY(QString ashoreUnit READ ashoreUnit NOTIFY ashoreUnitChanged)
    Q_PROPERTY(bool isEmpty READ isEmpty NOTIFY isEmptyChanged)
    Q_PROPERTY(bool isLookLocked READ isLookLocked NOTIFY lookLockedChanged)
    Q_PROPERTY(QString currentSkin READ currentSkin NOTIFY currentSkinChanged)
    Q_PROPERTY(QStringList availableSkins READ availableSkins CONSTANT)

public:
    explicit InTownViewModel(QObject *parent = nullptr);
    ~InTownViewModel() override = default;

    static InTownViewModel *instance();
    static InTownViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    QString emptyLine() const { return QStringLiteral("No plan for this place yet."); }
    QString title() const { return QStringLiteral("In Town"); }
    QString placeName() const { return m_placeName; }
    QString ashoreNumeral() const { return m_ashoreNumeral; }
    QString ashoreUnit() const { return m_ashoreUnit; }
    bool isEmpty() const { return m_isEmpty; }
    bool isLookLocked() const { return m_isLookLocked; }
    QString currentSkin() const { return m_currentSkin; }
    QStringList availableSkins() const {
        return {QStringLiteral("ocean"), QStringLiteral("sand"), QStringLiteral("forest"),
                QStringLiteral("glacier"), QStringLiteral("slate")};
    }

    void setPlaceName(const QString &name);
    void setAshore(const QString &numeral, const QString &unit);
    void setIsEmpty(bool empty);
    void applyLookLock(const QString &skin = QStringLiteral("ocean"));
    void clearLookLock();

signals:
    void emptyLineChanged();
    void titleChanged();
    void placeNameChanged();
    void ashoreNumeralChanged();
    void ashoreUnitChanged();
    void isEmptyChanged();
    void lookLockedChanged();
    void currentSkinChanged();

private:
    static InTownViewModel *s_instance;
    QString m_placeName;
    QString m_ashoreNumeral;
    QString m_ashoreUnit;
    bool m_isEmpty{true};
    bool m_isLookLocked{false};
    QString m_currentSkin{QStringLiteral("ocean")};
};

