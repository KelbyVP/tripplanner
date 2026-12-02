/**
 * Ticket 41. Travel form, route pins, drive vault/worker, and the update
 * feed live in their own types. The sheet and the upload transport call them.
 */
import { describe, it } from "node:test"
import assert from "node:assert/strict"
import { readFileSync } from "node:fs"
import { join } from "node:path"
import { repoRoot } from "../support/repo-root.js"

const root = repoRoot()
const read = (rel) => readFileSync(join(root, rel), "utf8")

describe("host view-model splits", () => {
  it("moves travel mapping, pins, and share text out of the sheet", () => {
    const sheet = read("features/travel/qml/TravelItemSheet.qml")
    const map = read("features/travel/qml/FlightRouteMap.qml")
    const form = read("features/travel/TravelItemForm.cpp")
    const vm = read("features/travel/TravelItemViewModel.cpp")
    assert.match(sheet, /beginClone\(item\)/)
    assert.match(sheet, /Travel\.editor\.save\(/)
    assert.doesNotMatch(sheet, /saveFlightWithLegs/)
    assert.match(read("features/travel/TravelItemEditor.cpp"), /saveFlightWithLegs/)
    assert.match(sheet, /beginNew\(/)
    assert.doesNotMatch(sheet, /current === "kelby"/)
    assert.match(map, /Travel\.pinX\(index, routeMap\.stopCount, routeMap\.width\)/)
    assert.doesNotMatch(map, /usableW/)
    assert.match(form, /TravelItemForm::partnerOf/)
    assert.match(form, /"kelby"/)
    assert.match(read("features/travel/TravelRoutePins.cpp"), /width - 64\.0/)
    assert.match(vm, /TravelItemShareFormatter::format/)
    assert.match(vm, /TravelRoutePins::pinX/)
    assert.match(read("features/travel/TravelItemShareFormatter.cpp"), /Are We There Yet Flight Info/)
    assert.match(read("app/AppServices.cpp"), /qmlRegisterUncreatableType<TravelItemForm>/)
  })

  it("splits the drive token vault, the read worker, and the two consent pages", () => {
    const upload = read("host/DriveUploadTransport.cpp")
    const signIn = read("host/DriveConsentSignIn.cpp")
    const cmake = read("host/CMakeLists.txt")
    assert.match(upload, /DriveTokenVault::mintPkceVerifier/)
    assert.match(upload, /m_reads->enqueue/)
    assert.doesNotMatch(upload, /QString mintPkceVerifier/)
    assert.match(read("host/DriveReadWorker.cpp"), /driveUploadBody/)
    assert.match(read("host/AndroidDriveAuthorizer.cpp"), /class DriveIntentPump/)
    assert.match(read("host/AndroidDriveAuthorizer.cpp"), /requestAndroidDriveAccess/)
    assert.match(signIn, /installAndroidDriveAuthorizer\(m_transport\)/)
    assert.match(signIn, /DesktopDriveConsent::openPage/)
    assert.doesNotMatch(signIn, /QJniObject/)
    assert.match(read("host/DesktopDriveConsent.cpp"), /QDesktopServices::openUrl/)
    for (const name of [
      "DriveTokenVault.cpp",
      "DriveReadWorker.cpp",
      "AndroidDriveAuthorizer.cpp",
      "DesktopDriveConsent.cpp",
      "TravelItemForm.cpp",
      "TravelItemEditor.cpp",
      "TravelRoutePins.cpp",
    ]) {
      assert.match(cmake, new RegExp(name.replace(".", "\\.")))
    }
  })

  it("reads the update feed through IHttpGet and installs through IPackageInstaller", () => {
    const service = read("host/UpdateService.cpp")
    const cmake = read("host/CMakeLists.txt")
    assert.match(service, /AppVersion::versionCodeFrom/)
    assert.match(read("kit/AppVersion.h"), /maj \* 10000/)
    assert.match(service, /UpdateFeed::fromManifest/)
    assert.match(service, /UpdateDownloader::save/)
    assert.doesNotMatch(service, /QNetworkReply/)
    assert.match(read("host/QNetworkHttpGet.cpp"), /QNetworkReply/)
    assert.match(read("client/platform/IHttpGet.h"), /class IHttpGet/)
    assert.match(read("client/platform/IPackageInstaller.h"), /class IPackageInstaller/)
    assert.match(read("host/AndroidPackageInstaller.cpp"), /canRequestPackageInstalls/)
    assert.match(read("host/UpdateApplier.cpp"), /AndroidPackageInstaller/)
    for (const name of [
      "QNetworkHttpGet.cpp",
      "UpdateFeed.cpp",
      "UpdateDownloader.cpp",
      "AndroidPackageInstaller.cpp",
    ]) {
      assert.match(cmake, new RegExp(name.replace(".", "\\.")))
    }
  })
})
