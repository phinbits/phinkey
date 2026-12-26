import SwiftUI

/// VNI or Telex, on the general page and at the first start.
struct MethodPicker: View {
    @ObservedObject var model: SettingsModel

    var body: some View {
        Picker("Kiểu gõ", selection: model.binding("method", default: "vni")) {
            Text("VNI").tag("vni")
            Text("Telex").tag("telex")
        }
        .pickerStyle(.segmented).labelsHidden().fixedSize()
    }
}
