#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "InTownInterviewSession.h"
#include "InTownInterviewVM.h"
#include "InTownPack.h"
#include "InTownShortlistVM.h"
#include "InTownVoteService.h"
#include "TasteProfileService.h"

class QQmlEngine;
class QJSEngine;

// Brief 20 PR 2, K3. The pack is a resource of TripPlannerInTown, under the
// TripPlanner QML prefix. C++ tests that need a different file call setPackPath.
#define TP_INTOWN_PACK_DEFAULT \
    ":/qt/qml/TripPlanner/kit/data/intown/packs/2026.08.1.json"

// Brief 20 K1, K25, K26. In Town ViewModel for the place window overlay.
// QML binds InTown.* exclusively; at-rest copy is "No plan for this place yet."
// The interview (PR 2) and the pack-backed ballot (PR 5 client half) both land
// here so the screen computes nothing.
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

    // Brief 20 K25/K26. The one at-rest line a window paints, and the fixed
    // control labels. Word budget holds the bind names; this file pins the words.
    Q_PROPERTY(bool hasProfile READ hasProfile NOTIFY stateChanged)
    Q_PROPERTY(QString statusLine READ statusLine NOTIFY stateChanged)
    Q_PROPERTY(QString offlineNote READ offlineNote CONSTANT)
    Q_PROPERTY(QString beginLabel READ beginLabel CONSTANT)
    Q_PROPERTY(QString retakeLabel READ retakeLabel CONSTANT)
    Q_PROPERTY(QString cantLabel READ cantLabel CONSTANT)
    Q_PROPERTY(QString skipLabel READ skipLabel CONSTANT)

    // Interview plate: one question at a time, driven by the pack.
    Q_PROPERTY(bool interviewActive READ interviewActive NOTIFY stateChanged)
    Q_PROPERTY(int interviewQuestionCount READ interviewQuestionCount NOTIFY stateChanged)
    Q_PROPERTY(int interviewQuestionNumber READ interviewQuestionNumber NOTIFY stateChanged)
    Q_PROPERTY(QString interviewPrompt READ interviewPrompt NOTIFY stateChanged)
    Q_PROPERTY(QString interviewType READ interviewType NOTIFY stateChanged)
    Q_PROPERTY(QVariantList interviewChips READ interviewChips NOTIFY stateChanged)
    Q_PROPERTY(QStringList interviewOptionLabels READ interviewOptionLabels NOTIFY stateChanged)
    Q_PROPERTY(QString progressLine READ progressLine NOTIFY stateChanged)
    Q_PROPERTY(QString interviewNextLabel READ interviewNextLabel CONSTANT)
    Q_PROPERTY(QString interviewBackLabel READ interviewBackLabel CONSTANT)
    Q_PROPERTY(QString interviewDoneLabel READ interviewDoneLabel CONSTANT)
    Q_PROPERTY(QString interviewMinusLabel READ interviewMinusLabel CONSTANT)
    Q_PROPERTY(QString interviewPlusLabel READ interviewPlusLabel CONSTANT)

    // Shortlist plate: pack-backed drawn cards and this traveler's ballot.
    Q_PROPERTY(bool shortlistReady READ shortlistReady NOTIFY stateChanged)
    Q_PROPERTY(QString placeHeading READ placeHeading NOTIFY stateChanged)
    Q_PROPERTY(QString heroLine READ heroLine NOTIFY stateChanged)
    Q_PROPERTY(QVariantList cards READ cards NOTIFY stateChanged)
    Q_PROPERTY(int effectiveAshoreMinutes READ effectiveAshoreMinutes NOTIFY stateChanged)
    Q_PROPERTY(QString effectiveAshoreLine READ effectiveAshoreLine NOTIFY stateChanged)
    Q_PROPERTY(QString ashoreBreakdownLine READ ashoreBreakdownLine NOTIFY stateChanged)
    Q_PROPERTY(QString breakdownButtonLabel READ breakdownButtonLabel CONSTANT)
    Q_PROPERTY(bool breakdownOpen READ breakdownOpen NOTIFY breakdownOpenChanged)
    Q_PROPERTY(QString partySplitLine READ partySplitLine NOTIFY stateChanged)

public:
    explicit InTownViewModel(const QString &profileStorageDir, QObject *parent = nullptr);
    ~InTownViewModel() override;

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

    Q_INVOKABLE void setPlaceName(const QString &name);
    Q_INVOKABLE void setAshore(const QString &numeral, const QString &unit);
    Q_INVOKABLE void setIsEmpty(bool empty);
    void applyLookLock(const QString &skin = QStringLiteral("ocean"));
    void clearLookLock();

    // Brief 20 PR 2 / PR 5. All copy below is fixed chrome or composed state;
    // per-place words come from the pack through the interview and cards binds.
    bool hasProfile() const;
    QString statusLine() const;
    QString offlineNote() const { return QStringLiteral("Offline"); }
    QString beginLabel() const { return QStringLiteral("Begin"); }
    QString retakeLabel() const { return QStringLiteral("Retake"); }
    QString cantLabel() const { return QStringLiteral("Can't"); }
    QString skipLabel() const { return QStringLiteral("Skip"); }

    bool interviewActive() const { return m_interview.active(); }
    int interviewQuestionCount() const { return m_interview.questionCount(); }
    int interviewQuestionNumber() const { return m_interview.questionNumber(); }
    QString interviewPrompt() const;
    QString interviewType() const;
    QVariantList interviewChips() const;
    QStringList interviewOptionLabels() const;
    QString progressLine() const;
    QString interviewNextLabel() const { return QStringLiteral("Next"); }
    QString interviewBackLabel() const { return QStringLiteral("Back"); }
    QString interviewDoneLabel() const { return QStringLiteral("Done"); }
    QString interviewMinusLabel() const { return QStringLiteral("-"); }
    QString interviewPlusLabel() const { return QStringLiteral("+"); }

    bool shortlistReady() const { return m_placeOpen; }
    QString placeHeading() const;
    QString heroLine() const;
    QVariantList cards() const;
    int effectiveAshoreMinutes() const;
    QString effectiveAshoreLine() const;
    QString ashoreBreakdownLine() const;
    QString breakdownButtonLabel() const { return QStringLiteral("?"); }
    bool breakdownOpen() const { return m_breakdownOpen; }
    QString partySplitLine() const;

    void setAllowGenericFallback(bool allow) { m_allowGenericFallback = allow; }
    bool allowGenericFallback() const { return m_allowGenericFallback; }

    // K19/K18 through kit: budgeted duration plus return travel against that
    // day's deadline. Pure so tests pin it without a window.
    static bool cardFits(const InTownOption &option, double townLat, double townLon,
                         int deadlineMin, int earliestStartMin, bool stayDay);

    Q_INVOKABLE void setTravelerRoster(const QStringList &roster);
    Q_INVOKABLE void setCurrentTraveler(const QString &travelerId);
    Q_INVOKABLE void setOffline(bool offline);
    Q_INVOKABLE void setPackPath(const QString &path);
    Q_INVOKABLE void setShoreDeductions(int tenderOutMin, int tenderBackMin,
                                        int queueMin, int transitEachWayMin, int bufferMin);
    Q_INVOKABLE void toggleBreakdown();
    Q_INVOKABLE void recordTravelerTopVote(const QString &travelerId, const QString &optionId);

    Q_INVOKABLE void openPlace(const QString &placeName, const QString &country,
                               int deadlineMin = 0, int earliestStartMin = 0);
    Q_INVOKABLE void beginInterview();
    Q_INVOKABLE void toggleInterviewChip(const QString &label);
    Q_INVOKABLE void setInterviewChoice(const QString &label);
    Q_INVOKABLE void setInterviewNumber(int minutes);
    Q_INVOKABLE void setInterviewText(const QString &text);
    Q_INVOKABLE void nextInterviewQuestion();
    Q_INVOKABLE void backInterviewQuestion();
    Q_INVOKABLE void finishInterview();
    Q_INVOKABLE void retakeInterview();
    Q_INVOKABLE void tapCard(const QString &optionId); // K24 cycle
    Q_INVOKABLE void cantCard(const QString &optionId); // K6
    Q_INVOKABLE void skipCard(const QString &optionId);
    Q_INVOKABLE int rankFor(const QString &optionId) const;
    Q_INVOKABLE QString markFor(const QString &optionId) const;
    Q_INVOKABLE int interviewNumberValue() const;

signals:
    void emptyLineChanged();
    void titleChanged();
    void placeNameChanged();
    void ashoreNumeralChanged();
    void ashoreUnitChanged();
    void isEmptyChanged();
    void lookLockedChanged();
    void currentSkinChanged();
    void stateChanged();
    void breakdownOpenChanged();

private:
    friend class InTownInterviewVM;
    friend class InTownShortlistVM;

    void refresh();
    void ensurePackLoaded();
    const InTownPlace *activePlace() const;

    static InTownViewModel *s_instance;
    QString m_placeName;
    QString m_ashoreNumeral;
    QString m_ashoreUnit;
    bool m_isEmpty{true};
    bool m_isLookLocked{false};
    QString m_currentSkin{QStringLiteral("ocean")};

    TasteProfileService m_taste;
    InTownVoteService m_votes;
    InTownPack m_pack;
    InTownPlace m_fallbackPlace;
    bool m_usingFallbackPlace{false};
    bool m_allowGenericFallback{false};
    QString m_packPath{QStringLiteral(TP_INTOWN_PACK_DEFAULT)};
    bool m_packLoaded{false};
    QString m_travelerId{QStringLiteral("kelby")};
    QStringList m_roster;
    bool m_offline{false};
    bool m_placeOpen{false};
    bool m_breakdownOpen{false};
    QString m_country;
    int m_deadlineMin{0};
    int m_earliestStartMin{0};
    int m_tenderOutMin{0};
    int m_tenderBackMin{0};
    int m_queueMin{15};
    int m_transitEachWayMin{15};
    int m_bufferMin{15};
    InTownInterviewSession m_session;
    InTownInterviewVM m_interview;
    InTownShortlistVM m_shortlist;
};
