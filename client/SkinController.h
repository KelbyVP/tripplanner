#pragma once

#include <QColor>
#include <QObject>
#include <QQmlEngine>
#include <QString>

#include "SkinCatalogue.h"
#include "StartupPaintGate.h"

/// The current skin, exposed to QML as the singleton `Skin`.
///
/// The choice is device-local: persist() writes it and restore() reads it back
/// on the next start. Ctrl+T cycles. No automatic proposals (K14).
class SkinController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Skin)
    QML_SINGLETON

    Q_PROPERTY(QString skinId READ skinId NOTIFY skinChanged)
    Q_PROPERTY(QString skinName READ skinName NOTIFY skinChanged)
    Q_PROPERTY(QColor kraft READ kraft NOTIFY skinChanged)
    Q_PROPERTY(QColor card READ card NOTIFY skinChanged)
    Q_PROPERTY(QColor frame READ frame NOTIFY skinChanged)
    Q_PROPERTY(QColor ink READ ink NOTIFY skinChanged)
    Q_PROPERTY(QColor muted READ muted NOTIFY skinChanged)
    Q_PROPERTY(QColor penRed READ penRed NOTIFY skinChanged)
    Q_PROPERTY(QColor stampFill READ stampFill NOTIFY skinChanged)
    Q_PROPERTY(QColor navy READ navy NOTIFY skinChanged)
    Q_PROPERTY(QColor rule READ rule NOTIFY skinChanged)
    Q_PROPERTY(QColor tape READ tape NOTIFY skinChanged)
    Q_PROPERTY(QColor grainLight READ grainLight NOTIFY skinChanged)
    Q_PROPERTY(QColor grainDark READ grainDark NOTIFY skinChanged)
    Q_PROPERTY(QColor ok READ ok NOTIFY skinChanged)
    Q_PROPERTY(QColor warn READ warn NOTIFY skinChanged)
    Q_PROPERTY(QColor alert READ alert NOTIFY skinChanged)
    Q_PROPERTY(qreal radiusCard READ radiusCard CONSTANT)
    Q_PROPERTY(QString fontSerif READ fontSerif CONSTANT)
    Q_PROPERTY(QString fontSans READ fontSans CONSTANT)
    Q_PROPERTY(QString fontScript READ fontScript CONSTANT)
    // False until the first frame has been marked, so the grain canvas does not
    // paint its loop on the open path.
    Q_PROPERTY(bool startupPaint READ startupPaint NOTIFY startupPaintChanged)
    // TDD 01 6.4.10, gap S6. The two derived alphas Theme.qml used to compose.
    // They are palette rows now, so nothing in QML writes Qt.rgba() over a skin
    // token.
    Q_PROPERTY(QColor marginRule READ marginRule NOTIFY skinChanged)
    Q_PROPERTY(QColor scrim READ scrim NOTIFY skinChanged)
    // app-spec 4.2's persistent frame, on its two grounds. Properties rather
    // than an invokable pair, because a binding must repaint on Ctrl+T and a
    // function call reads no notifying property.
    Q_PROPERTY(QColor frameInk READ frameInk NOTIFY skinChanged)
    Q_PROPERTY(QColor frameInkDark READ frameInkDark NOTIFY skinChanged)
    Q_PROPERTY(QColor frameGround READ frameGround NOTIFY skinChanged)
    Q_PROPERTY(QColor frameGroundDark READ frameGroundDark NOTIFY skinChanged)
    Q_PROPERTY(QColor frameStatusInk READ frameStatusInk NOTIFY skinChanged)
    Q_PROPERTY(QColor frameStatusInkDark READ frameStatusInkDark NOTIFY skinChanged)
    // The nav bar's four inks, for the same reason. They reached QML as
    // tabInk(selected, dark) until the second review of step 3.11: a binding
    // that calls a function captures no notifying property, so the bar kept the
    // previous skin's ink after Ctrl+T while its ground repainted beneath it.
    Q_PROPERTY(QColor navSelected READ navSelected NOTIFY skinChanged)
    Q_PROPERTY(QColor navUnselected READ navUnselected NOTIFY skinChanged)
    Q_PROPERTY(QColor navSelectedDark READ navSelectedDark NOTIFY skinChanged)
    Q_PROPERTY(QColor navUnselectedDark READ navUnselectedDark NOTIFY skinChanged)
    // Defect D-8. Ten QML sites composed a colour from a state with a ternary
    // over two RAW roles - `nav.dark ? Skin.navy : Skin.kraft` and its kin. The
    // C++ sweep had refused that shape since step 3.11; the QML sweep only ever
    // refused Qt.rgba / darker / lighter / tint, so the split came back on the
    // side nobody was watching. These are the states those sites now name.
    Q_PROPERTY(QColor shellSurround READ shellSurround NOTIFY skinChanged)
    Q_PROPERTY(QColor shellSurroundPhone READ shellSurroundPhone NOTIFY skinChanged)
    Q_PROPERTY(QColor shellEdge READ shellEdge NOTIFY skinChanged)
    Q_PROPERTY(QColor shellEdgePhone READ shellEdgePhone NOTIFY skinChanged)
    Q_PROPERTY(QColor navGround READ navGround NOTIFY skinChanged)
    Q_PROPERTY(QColor navGroundDark READ navGroundDark NOTIFY skinChanged)
    Q_PROPERTY(QColor navEdge READ navEdge NOTIFY skinChanged)
    Q_PROPERTY(QColor navEdgeDark READ navEdgeDark NOTIFY skinChanged)
    Q_PROPERTY(QColor cameraChoiceOn READ cameraChoiceOn NOTIFY skinChanged)
    Q_PROPERTY(QColor cameraChoiceOff READ cameraChoiceOff NOTIFY skinChanged)
    Q_PROPERTY(QColor tabChoiceOn READ tabChoiceOn NOTIFY skinChanged)
    Q_PROPERTY(QColor tabChoiceOff READ tabChoiceOff NOTIFY skinChanged)
    Q_PROPERTY(QColor tabChoiceOnText READ tabChoiceOnText NOTIFY skinChanged)
    Q_PROPERTY(QColor tabChoiceOffText READ tabChoiceOffText NOTIFY skinChanged)
    Q_PROPERTY(QColor captureButton READ captureButton NOTIFY skinChanged)
    Q_PROPERTY(QColor captureButtonDown READ captureButtonDown NOTIFY skinChanged)
    Q_PROPERTY(QColor shutterLive READ shutterLive NOTIFY skinChanged)
    Q_PROPERTY(QColor shutterRest READ shutterRest NOTIFY skinChanged)
    Q_PROPERTY(QColor shutterLiveEdge READ shutterLiveEdge NOTIFY skinChanged)
    Q_PROPERTY(QColor shutterRestEdge READ shutterRestEdge NOTIFY skinChanged)
    Q_PROPERTY(QColor intownSelected READ intownSelected NOTIFY skinChanged)
    Q_PROPERTY(QColor intownIdle READ intownIdle NOTIFY skinChanged)
    Q_PROPERTY(QColor intownSelectedEdge READ intownSelectedEdge NOTIFY skinChanged)
    Q_PROPERTY(QColor intownIdleEdge READ intownIdleEdge NOTIFY skinChanged)
    Q_PROPERTY(QColor intownRankedEdge READ intownRankedEdge NOTIFY skinChanged)
    Q_PROPERTY(QColor intownTooFar READ intownTooFar NOTIFY skinChanged)
    Q_PROPERTY(QColor intownFit READ intownFit NOTIFY skinChanged)
    Q_PROPERTY(QColor actionButtonOn READ actionButtonOn NOTIFY skinChanged)
    Q_PROPERTY(QColor actionButtonOff READ actionButtonOff NOTIFY skinChanged)
    Q_PROPERTY(QColor actionButtonOnText READ actionButtonOnText NOTIFY skinChanged)
    Q_PROPERTY(QColor actionButtonOffText READ actionButtonOffText NOTIFY skinChanged)
    Q_PROPERTY(QColor routePinFinal READ routePinFinal NOTIFY skinChanged)
    Q_PROPERTY(QColor routePinWay READ routePinWay NOTIFY skinChanged)
    Q_PROPERTY(QColor routePinFinalDot READ routePinFinalDot NOTIFY skinChanged)
    Q_PROPERTY(QColor routePinWayDot READ routePinWayDot NOTIFY skinChanged)
    // Brief 22 K5. The luggage balance bar states.
    Q_PROPERTY(QColor luggageRoomy READ luggageRoomy NOTIFY skinChanged)
    Q_PROPERTY(QColor luggageNear READ luggageNear NOTIFY skinChanged)
    Q_PROPERTY(QColor luggageOver READ luggageOver NOTIFY skinChanged)
    // memories-layout-1002. The Memories take row's Talk cell at rest and
    // while a take records, the filter chips' two text states, and the bin's
    // can stroke. Properties, not an invokable, so the bindings repaint on
    // Ctrl+T.
    Q_PROPERTY(QColor talkLive READ talkLive NOTIFY skinChanged)
    Q_PROPERTY(QColor talkRest READ talkRest NOTIFY skinChanged)
    Q_PROPERTY(QColor talkLiveText READ talkLiveText NOTIFY skinChanged)
    Q_PROPERTY(QColor talkRestText READ talkRestText NOTIFY skinChanged)
    Q_PROPERTY(QColor memoriesFilterOnText READ memoriesFilterOnText NOTIFY skinChanged)
    Q_PROPERTY(QColor memoriesFilterOffText READ memoriesFilterOffText NOTIFY skinChanged)
    Q_PROPERTY(QColor binCanStroke READ binCanStroke NOTIFY skinChanged)
    // The emergency sheet's Dial button, primary vs secondary.
    Q_PROPERTY(QColor emergencyDialOn READ emergencyDialOn NOTIFY skinChanged)
    Q_PROPERTY(QColor emergencyDialOff READ emergencyDialOff NOTIFY skinChanged)
    Q_PROPERTY(QColor emergencyDialOnEdge READ emergencyDialOnEdge NOTIFY skinChanged)
    Q_PROPERTY(QColor emergencyDialOffEdge READ emergencyDialOffEdge NOTIFY skinChanged)
    Q_PROPERTY(QColor emergencyDialOnText READ emergencyDialOnText NOTIFY skinChanged)
    Q_PROPERTY(QColor emergencyDialOffText READ emergencyDialOffText NOTIFY skinChanged)

public:
    // No default argument: Qt would pick it over create() for the singleton.
    explicit SkinController(QObject *parent);

    /// The one Skin the application and Leave-by share.
    static SkinController *instance();
    static SkinController *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    /// Forces the next SkinController to start on programme, whatever the
    /// device stored. Look-lock captures must paint one known skin.
    static void setLookLock(bool lookLock);
    static bool lookLock();

    QString skinId() const { return m_tokens.id; }
    QString skinName() const { return m_tokens.name; }
    QColor kraft() const { return m_tokens.kraft; }
    QColor card() const { return m_tokens.card; }
    QColor frame() const { return m_tokens.frame; }
    QColor ink() const { return m_tokens.ink; }
    QColor muted() const { return m_tokens.muted; }
    QColor penRed() const { return m_tokens.penRed; }
    QColor stampFill() const { return m_tokens.stampFill; }
    QColor navy() const { return m_tokens.navy; }
    QColor rule() const { return m_tokens.rule; }
    QColor tape() const { return m_tokens.tape; }
    QColor grainLight() const { return m_tokens.grainLight; }
    QColor grainDark() const { return m_tokens.grainDark; }
    QColor ok() const { return m_tokens.ok; }
    QColor warn() const { return m_tokens.warn; }
    QColor alert() const { return m_tokens.alert; }
    qreal radiusCard() const { return 16; }
    QString fontSerif() const { return QStringLiteral("Source Serif 4"); }
    QString fontSans() const { return QStringLiteral("Inter"); }
    QString fontScript() const { return QStringLiteral("Dancing Script"); }

    const SkinTokens &tokens() const { return m_tokens; }

    QColor marginRule() const;
    QColor scrim() const;

    /// A state word to a colour, through the one table (SemanticPalette).
    ///
    /// NOT invokable, and no colour on this class ever may be: a QML binding
    /// that calls a function records no dependency on skinChanged, so it paints
    /// once and then goes stale on Ctrl+T. QML reads colours as properties.
    /// tools/verify-ui.ps1 fails on any Q_INVOKABLE QColor.
    QColor colorFor(const QString &state) const;

    /// One nav ink. The selected x dark pair is resolved in the palette.
    QColor tabInk(bool selected, bool dark) const;
    QColor navSelected() const { return tabInk(true, false); }
    QColor navUnselected() const { return tabInk(false, false); }
    QColor navSelectedDark() const { return tabInk(true, true); }
    QColor navUnselectedDark() const { return tabInk(false, true); }

    /// app-spec 4.2's persistent frame. PersistentFrame.qml composed these
    /// from two raw tokens until the review of step 3.10 - the gap S6 split
    /// wearing a QML ternary, and how the status strip came to paint penRed on
    /// navy. QML names the ground it is on; the palette decides the colour.
    QColor frameInk() const;
    QColor frameInkDark() const;
    QColor frameGround() const;
    QColor frameGroundDark() const;
    QColor frameStatusInk() const;
    QColor frameStatusInkDark() const;

    /// Defect D-8's twelve states. Each is one `colorFor()` row, so the token
    /// behind it is named in kit/SemanticPalette.cpp and nowhere else.
    QColor shellSurround() const { return colorFor(QStringLiteral("shellSurround")); }
    QColor shellSurroundPhone() const
    {
        return colorFor(QStringLiteral("shellSurroundPhone"));
    }
    QColor shellEdge() const { return colorFor(QStringLiteral("shellEdge")); }
    QColor shellEdgePhone() const { return colorFor(QStringLiteral("shellEdgePhone")); }
    QColor navGround() const { return colorFor(QStringLiteral("navGround")); }
    QColor navGroundDark() const { return colorFor(QStringLiteral("navGroundDark")); }
    QColor navEdge() const { return colorFor(QStringLiteral("navEdge")); }
    QColor navEdgeDark() const { return colorFor(QStringLiteral("navEdgeDark")); }
    QColor cameraChoiceOn() const { return colorFor(QStringLiteral("cameraChoiceOn")); }
    QColor cameraChoiceOff() const
    {
        return colorFor(QStringLiteral("cameraChoiceOff"));
    }
    QColor tabChoiceOn() const { return colorFor(QStringLiteral("tabChoiceOn")); }
    QColor tabChoiceOff() const { return colorFor(QStringLiteral("tabChoiceOff")); }
    QColor tabChoiceOnText() const { return colorFor(QStringLiteral("tabChoiceOnText")); }
    QColor tabChoiceOffText() const { return colorFor(QStringLiteral("tabChoiceOffText")); }
    QColor captureButton() const { return colorFor(QStringLiteral("captureButton")); }
    QColor captureButtonDown() const
    {
        return colorFor(QStringLiteral("captureButtonDown"));
    }
    QColor shutterLive() const { return colorFor(QStringLiteral("shutterLive")); }
    QColor shutterRest() const { return colorFor(QStringLiteral("shutterRest")); }
    QColor shutterLiveEdge() const { return colorFor(QStringLiteral("shutterLiveEdge")); }
    QColor shutterRestEdge() const { return colorFor(QStringLiteral("shutterRestEdge")); }
    QColor intownSelected() const { return colorFor(QStringLiteral("intownSelected")); }
    QColor intownIdle() const { return colorFor(QStringLiteral("intownIdle")); }
    QColor intownSelectedEdge() const { return colorFor(QStringLiteral("intownSelectedEdge")); }
    QColor intownIdleEdge() const { return colorFor(QStringLiteral("intownIdleEdge")); }
    QColor intownRankedEdge() const { return colorFor(QStringLiteral("intownRankedEdge")); }
    QColor intownTooFar() const { return colorFor(QStringLiteral("intownTooFar")); }
    QColor intownFit() const { return colorFor(QStringLiteral("intownFit")); }
    QColor actionButtonOn() const { return colorFor(QStringLiteral("actionButtonOn")); }
    QColor actionButtonOff() const { return colorFor(QStringLiteral("actionButtonOff")); }
    QColor actionButtonOnText() const { return colorFor(QStringLiteral("actionButtonOnText")); }
    QColor actionButtonOffText() const { return colorFor(QStringLiteral("actionButtonOffText")); }
    QColor routePinFinal() const { return colorFor(QStringLiteral("routePinFinal")); }
    QColor routePinWay() const { return colorFor(QStringLiteral("routePinWay")); }
    QColor routePinFinalDot() const { return colorFor(QStringLiteral("routePinFinalDot")); }
    QColor routePinWayDot() const { return colorFor(QStringLiteral("routePinWayDot")); }
    QColor luggageRoomy() const { return colorFor(QStringLiteral("luggageRoomy")); }
    QColor luggageNear() const { return colorFor(QStringLiteral("luggageNear")); }
    QColor luggageOver() const { return colorFor(QStringLiteral("luggageOver")); }
    QColor talkLive() const { return colorFor(QStringLiteral("talkLive")); }
    QColor talkRest() const { return colorFor(QStringLiteral("talkRest")); }
    QColor talkLiveText() const { return colorFor(QStringLiteral("talkLiveText")); }
    QColor talkRestText() const { return colorFor(QStringLiteral("talkRestText")); }
    QColor memoriesFilterOnText() const
    {
        return colorFor(QStringLiteral("memoriesFilterOnText"));
    }
    QColor memoriesFilterOffText() const
    {
        return colorFor(QStringLiteral("memoriesFilterOffText"));
    }
    QColor binCanStroke() const { return colorFor(QStringLiteral("binCanStroke")); }
    QColor emergencyDialOn() const { return colorFor(QStringLiteral("emergencyDialOn")); }
    QColor emergencyDialOff() const { return colorFor(QStringLiteral("emergencyDialOff")); }
    QColor emergencyDialOnEdge() const { return colorFor(QStringLiteral("emergencyDialOnEdge")); }
    QColor emergencyDialOffEdge() const { return colorFor(QStringLiteral("emergencyDialOffEdge")); }
    QColor emergencyDialOnText() const { return colorFor(QStringLiteral("emergencyDialOnText")); }
    QColor emergencyDialOffText() const { return colorFor(QStringLiteral("emergencyDialOffText")); }

    Q_INVOKABLE void setSkin(const QString &id);
    Q_INVOKABLE void cycle();
    Q_INVOKABLE void markStartup(const QString &name) const;

    bool startupPaint() const { return m_paint.released(); }
    void releaseStartupPaint();

signals:
    void skinChanged();
    void startupPaintChanged();

private:
    void apply(const SkinTokens &tokens);
    void persist() const;
    void restore();

    SkinTokens m_tokens;
    StartupPaintGate m_paint;
};
