import QtQuick
import QtTest
import TripPlanner.Skin
import TripPlanner.Money

TestCase {
    id: suite
    name: "MoneySkinBindings"
    when: windowShown
    width: 400
    height: 900

    function cleanup() {
        Skin.setSkin("programme")
    }

    Component {
        id: moneyComponent
        MoneyScreen {
            width: 360
            height: 640
        }
    }

    Component {
        id: envelopeComponent
        CashEnvelopeCard {
            width: 360
        }
    }

    Component {
        id: exchangeComponent
        ExchangeRateCard {
            width: 360
        }
    }

    Component {
        id: tipComponent
        TipCalculatorCard {
            width: 360
        }
    }

    function walk(node, visit, seen) {
        if (!node || seen.indexOf(node) >= 0)
            return
        seen.push(node)
        visit(node)
        var kids = node.children
        if (kids) {
            for (var i = 0; i < kids.length; ++i)
                walk(kids[i], visit, seen)
        }
        if (node.contentItem)
            walk(node.contentItem, visit, seen)
    }

    function findText(root, sample) {
        var found = null
        walk(root, function(node) {
            if (found === null && node.text === sample)
                found = node
        }, [])
        return found
    }

    function findObjectName(root, name) {
        var found = null
        walk(root, function(node) {
            if (found === null && node.objectName === name)
                found = node
        }, [])
        return found
    }

    function hasWhiteRectangle(root) {
        var found = false
        walk(root, function(node) {
            if (found || node.text !== undefined || node.color === undefined || node.border === undefined)
                return
            if (node.color.r === 1 && node.color.g === 1 && node.color.b === 1 && node.color.a === 1)
                found = true
        }, [])
        return found
    }

    function test_money_screens_bind_real_skin_tokens() {
        // A missing Skin property warns at instantiation and leaves the
        // default colour or font. All four screens, all five skins.
        failOnWarning(/inkMuted/)
        failOnWarning(/fontDisplay/)
        failOnWarning(/property 'surface'/)
        failOnWarning(/Unable to assign \[undefined\]/)

        var ids = ["programme", "port", "deck", "night", "chartroom"]
        var beforeMuted = ""
        for (var i = 0; i < ids.length; ++i) {
            Skin.setSkin(ids[i])
            var money = createTemporaryObject(moneyComponent, suite)
            var envelope = createTemporaryObject(envelopeComponent, suite)
            var exchange = createTemporaryObject(exchangeComponent, suite)
            var tip = createTemporaryObject(tipComponent, suite)
            verify(money)
            verify(envelope)
            verify(exchange)
            verify(tip)

            var hero = findObjectName(envelope, "envelopeTarget")
            verify(hero)
            compare(hero.font.family, Skin.fontSerif)

            var exchangeLabel = findText(exchange, "EXCHANGE RATE")
            verify(exchangeLabel)
            compare(exchangeLabel.color.toString(), Skin.muted.toString())

            var tipLabel = findText(tip, "TIPPING ETIQUETTE")
            verify(tipLabel)
            compare(tipLabel.color.toString(), Skin.muted.toString())

            var emptyLabel = findText(money, Money.emptyLine)
            verify(emptyLabel)
            compare(emptyLabel.color.toString(), Skin.muted.toString())

            if (ids[i] === "programme")
                beforeMuted = exchangeLabel.color.toString()
            if (ids[i] === "deck") {
                verify(exchangeLabel.color.toString() !== beforeMuted)
                verify(!hasWhiteRectangle(exchange))
                verify(!hasWhiteRectangle(tip))
            }

            money.destroy()
            envelope.destroy()
            exchange.destroy()
            tip.destroy()
        }
    }
}
