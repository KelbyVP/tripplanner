#pragma once

class OnboardingViewModel;

/// Process-wide onboarding stack. The app calls this once before QML.
/// The stack reads TP_URL and posts through QNetworkArtworkTransport.
OnboardingViewModel *makeProductionOnboarding();
