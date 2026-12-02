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

    function resetMoney() {
        Money.setTipBill(35)
        Money.setTipCurrency("EUR")
        Money.setTipCategory("taxi")
        Money.setExchangeAmount(100)
        Money.setBaseCurrency("USD")
        Money.setTargetCurrency("EUR")
    }

    function test_exchange_rate_card_calculations() {
        resetMoney()
        var card = createTemporaryObject(exchangeCardComponent, this)
        verify(card)

        compare(card.amount, 100.0)
        compare(card.baseCurrency, "USD")
        compare(card.targetCurrency, "EUR")
        compare(Money.convertedLine, "100.00 USD  =  90.91 EUR")

        card.setBaseAmount(50)
        compare(card.amount, 50.0)
        compare(Money.convertedLine, "50.00 USD  =  45.45 EUR")

        card.swapCurrencies()
        compare(card.baseCurrency, "EUR")
        compare(card.targetCurrency, "USD")
        compare(Money.convertedLine, "50.00 EUR  =  55.00 USD")

        compare(card.showWhy, false)
        card.showWhy = true
        compare(card.showWhy, true)
        resetMoney()
    }

    function test_tip_calculator_card_calculations() {
        resetMoney()
        var tipCard = createTemporaryObject(tipCardComponent, this)
        verify(tipCard)

        compare(tipCard.billAmount, 35.0)
        compare(tipCard.currency, "EUR")
        compare(tipCard.category, "taxi")
        compare(Money.tipLine, "Tip: 1.00 EUR")
        compare(Money.totalLine, "Total: 36.00 EUR")

        tipCard.setCategory("dining")
        compare(tipCard.category, "dining")
        compare(Money.tipLine, "Tip: 3.50 EUR")
        compare(Money.totalLine, "Total: 38.50 EUR")

        tipCard.setBillAmount(50)
        compare(tipCard.billAmount, 50.0)
        compare(Money.tipLine, "Tip: 5.00 EUR")
        compare(Money.totalLine, "Total: 55.00 EUR")

        verify(tipCard.etiquetteText.length > 0)
        resetMoney()
    }
}
