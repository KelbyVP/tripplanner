import QtQuick
import QtTest
import TripPlanner.Skin
import TripPlanner.Money

TestCase {
    name: "ExchangeRateAndTipCards"
    when: windowShown
    width: 400
    height: 900

    Component {
        id: exchangeCardComponent
        ExchangeRateCard {
            width: 360
        }
    }

    Component {
        id: tipCardComponent
        TipCalculatorCard {
            width: 360
        }
    }

    function test_exchange_rate_card_calculations() {
        var card = createTemporaryObject(exchangeCardComponent, this)
        verify(card)

        // Default: 100 USD -> EUR
        compare(card.amount, 100.0)
        compare(card.baseCurrency, "USD")
        compare(card.targetCurrency, "EUR")
        // 100 / 1.10 ~ 90.91
        verify(card.convertedAmount > 90.0 && card.convertedAmount < 91.0)

        // Change base amount
        card.setBaseAmount(50)
        compare(card.amount, 50.0)
        verify(card.convertedAmount > 45.0 && card.convertedAmount < 46.0)

        // Swap direction: EUR -> USD
        card.swapCurrencies()
        compare(card.baseCurrency, "EUR")
        compare(card.targetCurrency, "USD")
        // 50 * 1.10 = 55.0
        compare(card.convertedAmount, 55.0)

        // Toggle why explanation
        compare(card.showWhy, false)
        card.showWhy = true
        compare(card.showWhy, true)
    }

    function test_tip_calculator_card_calculations() {
        var tipCard = createTemporaryObject(tipCardComponent, this)
        verify(tipCard)

        // Default: 35 EUR taxi
        compare(tipCard.billAmount, 35.0)
        compare(tipCard.currency, "EUR")
        compare(tipCard.category, "taxi")
        // taxi rounds up 35 -> 36, tip = 1.0
        compare(tipCard.tipAmount, 1.0)
        compare(tipCard.totalAmount, 36.0)

        // Switch to dining: 10%
        tipCard.setCategory("dining")
        compare(tipCard.category, "dining")
        compare(tipCard.tipAmount, 3.5)
        compare(tipCard.totalAmount, 38.5)

        // Change bill amount
        tipCard.setBillAmount(50)
        compare(tipCard.billAmount, 50.0)
        compare(tipCard.tipAmount, 5.0)
        compare(tipCard.totalAmount, 55.0)

        // Verify etiquette text is populated
        verify(tipCard.etiquetteText.length > 0)
    }
}
