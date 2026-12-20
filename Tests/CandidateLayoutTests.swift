import AppKit
import SwiftUI

// Checks of the macOS candidate window that need no installed input method:
// candidates on one line, Japanese mode, the keys that move and choose,
// placement by the caret, the panel that never takes the keyboard, what
// VoiceOver hears, appearance choices and holiday outfits. Nothing here puts a
// window on screen. They run with the other checks:
//
//   bash scripts/build.sh --test
//
// or, after a build, .build/Meowpuut.app/Contents/MacOS/Meowpuut --smoke

func runCandidateWindowChecks(_ h: inout SmokeHarness) {
    checkJapanese(&h)
    checkKeys(&h)
    checkPlacement(&h)
    checkPanel(&h)
    checkAnnouncements(&h)
    checkAppearance(&h)
    checkFestivals(&h)
    checkCats(&h)
}

private func checkJapanese(_ h: inout SmokeHarness) {
    let engine = Engine(mode: .japanese)
    let list = CandidateList(engine: engine)
    func type(_ keys: String) { for key in keys.utf8 { engine.key(Int32(key)) }; list.sync(chosen: false) }
    type("kanji")
    let row = engine.candidateRow(7)
    guard row.items.count > 1 else { h.check(false, "日語模式 kanji 有多個候選"); return }
    h.check(row.japanese.isEmpty, "日語模式的候選不加貓爪")
    let second = row.items[1]
    h.check(list.key(0xff53, modifiers: 0) == .redraw && engine.marked == second, "日語模式右鍵選到第二個")
    h.check(!confirmJapaneseCandidate(engine, key: 97, modifiers: 0) && !confirmJapaneseCandidate(engine, key: 32, modifiers: 1), "日語模式的字母與 Shift＋空格不當作確認")
    h.check(list.key(32, modifiers: 0) == .choose(second), "日語模式空格送出選中的候選")
    h.check(confirmJapaneseCandidate(engine, key: 46, modifiers: 0) && engine.takeCommit() == second.text + "。" && engine.snapshot.preedit.isEmpty,
            "日語模式句號送出選中的候選再加句號")
}

/// The whole way of a key: the engine, the shared rules, the layout the view draws.
private func checkKeys(_ h: inout SmokeHarness) {
    let engine = Engine(mode: .pinyin)
    let list = CandidateList(engine: engine)
    func type(_ keys: String) { for key in keys.utf8 { engine.key(Int32(key)) }; list.sync(chosen: false) }
    type("shi")
    let closed = list.layout()
    h.check(closed.cells.map(\.text) == engine.candidateRow(7).items.map(\.text) && closed.cells.map(\.number) == (1...7).map(String.init) && closed.arrow != nil,
            "收合列照引擎的前七個排，編號 1 到 7")
    h.check(list.key(51, modifiers: 0) == .choose(engine.candidateRow(7).items[2]), "按 3 選第三個")
    h.check(list.key(0xff54, modifiers: 0) == .redraw, "下方向鍵展開")
    let open = list.layout()
    h.check(open.open && open.total == min(256, engine.candidates().count) && Array(open.cells.prefix(7).map(\.text)) == closed.cells.map(\.text),
            "展開列出全部候選，收合時的前七個順序不變")
    h.check(open.tabs.contains { $0.kind == 1 } && open.tabs.filter { $0.kind == 4 }.count == 4, "展開有分類和聲調")
    if let fourth = open.tabs.first(where: { $0.kind == 4 && $0.tone == 4 }) {
        list.sift(fourth)
        let sifted = list.layout()
        h.check(sifted.total > 0 && sifted.total < open.total && sifted.cells.contains { $0.text == "是" } && !sifted.cells.contains { $0.text == "十" }, "第四聲有「是」沒有「十」")
        list.sift(fourth)
    }
    _ = list.key(0xff54, modifiers: 0)
    let lower = list.selected
    h.check(lower != nil && list.key(32, modifiers: 0) == lower.map(CandidateList.Outcome.choose), "往下移一列再按空格，選到那一個")
    if let lower { engine.pick(lower); h.check(engine.takeCommit() == lower.text, "展開後選的候選照樣上屏") }
    list.sync(chosen: true)

    engine.clear(); type("shi")
    h.check(list.key(0xff54, modifiers: 0) == .redraw && list.key(0xff1b, modifiers: 0) == .redraw && !list.layout().open && !engine.snapshot.preedit.isEmpty
            && list.key(0xff1b, modifiers: 0) == .pass, "Esc 先收合，再按一次才交給引擎")

    engine.clear(); engine.key(96); list.sync(chosen: false)
    h.check(list.key(0xff54, modifiers: 0) == .redraw && list.layout().total == engine.modulePhrases.count, "標點也一次列出全部")
    engine.clear(); engine.selectMode(.zhuyin); type("su3")
    list.configure(MPCandOptions(count: 5, vertical: 0, zhuyin: 0, plain: 0, picture: 0, max_width: 720, height: 40, pad: 8, number_gap: 5, paw: 13, lead: 5, trail: 2, bar: 28),
                   type: CandidateType(pixelSmall: true, pixelText: false, size: 16))
    list.sync(chosen: false)
    h.check(list.key(51, modifiers: 0) == .pass, "注音的數字鍵仍是聲調")
    h.check(list.layout().cells.map(\.number) == (1...5).map { "⇧\($0)" } && list.key(33, modifiers: 1) == .choose(engine.candidateRow(5).items[0]), "注音按 Shift 加數字選字，數量可改成 5")
}

private func checkAnnouncements(_ h: inout SmokeHarness) {
    let engine = Engine(mode: .pinyin)
    for key in "shi".utf8 { engine.key(Int32(key)) }
    let controller = CandidatePanelController(engine: engine)
    let screen = NSRect(x: 0, y: 0, width: 1440, height: 900), caret = NSRect(x: 400, y: 500, width: 1, height: 18)
    func lay() { controller.layout(caret: caret, start: caret, screens: [CandidateScreen(frame: screen, visibleFrame: screen)]) }
    lay()
    let first = controller.list.selected?.text
    h.check(first != nil && controller.nextAnnouncement() == first && controller.nextAnnouncement() == nil, "同一個候選只報讀一次")
    controller.candidateChosen()
    h.check(controller.nextAnnouncement() == first, "選字後下一組首選同字也會報讀")
    controller.list.open(true); lay()
    h.check(controller.nextAnnouncement()?.contains("展") == true, "展開時報讀")
    controller.list.open(false); lay()
    h.check(controller.nextAnnouncement()?.contains("收") == true, "收起時報讀")
}

private func checkPlacement(_ h: inout SmokeHarness) {
    let screen = NSRect(x: 0, y: 0, width: 800, height: 600)
    var contained = true, clear = true
    for y: CGFloat in [0, 100, 290, 400, 580] {
        let caret = NSRect(x: 780, y: y, width: 2, height: 20)
        let frame = candidateFrame(size: NSSize(width: 300, height: 220), anchor: caret, bounds: screen)
        contained = contained && screen.contains(frame)
        clear = clear && !frame.intersects(caret)
    }
    h.check(contained, "候選窗留在螢幕內")
    h.check(clear, "候選窗不蓋住游標所在行")

    let size = NSSize(width: 360, height: 90)
    let margin = Desk.margin
    let middle = NSRect(x: 200, y: 300, width: 1, height: 18)
    let below = candidateFrame(size: size, anchor: middle, bounds: screen, margin: margin, lead: 32)
    h.check(below.maxY - margin.top == middle.minY - 6, "游標下方有空間時放在下方，距離 6 pt")
    h.check(below.minX + 32 == middle.minX, "第一個候選對齊游標")
    let low = NSRect(x: 200, y: 40, width: 1, height: 18)
    let above = candidateFrame(size: size, anchor: low, bounds: screen, margin: margin, lead: 32)
    h.check(above.minY + margin.bottom == low.maxY + 6, "下方放不下時改到游標上方")
    let right = candidateFrame(size: size, anchor: NSRect(x: 790, y: 300, width: 1, height: 18), bounds: screen, margin: margin, lead: 32)
    h.check(right.maxX - margin.right == screen.maxX, "靠右時整個候選列仍在螢幕內")
    let left = candidateFrame(size: size, anchor: NSRect(x: 2, y: 300, width: 1, height: 18), bounds: screen, margin: margin, lead: 32)
    h.check(left.minX + margin.left == screen.minX, "靠左時整個候選列仍在螢幕內")

    // Expanding keeps the side already in use while it fits.
    let tight = NSRect(x: 200, y: 260, width: 1, height: 18)
    h.check(candidateGoesBelow(height: 250, anchor: tight, bounds: screen, keeping: true), "展開時留在原本那一側")
    h.check(!candidateGoesBelow(height: 300, anchor: tight, bounds: screen, keeping: true), "原本那一側放不下才換邊")

    let displays = [NSRect(x: 0, y: 0, width: 1440, height: 900), NSRect(x: 1440, y: -180, width: 1920, height: 1080),
                    NSRect(x: 0, y: 900, width: 1440, height: 900)]
    h.check(candidateDisplay(for: NSRect(x: 2000, y: 100, width: 1, height: 18), screens: displays) == 1 &&
            candidateDisplay(for: NSRect(x: 300, y: 1200, width: 1, height: 18), screens: displays) == 2 &&
            candidateDisplay(for: NSRect(x: 300, y: 200, width: 1, height: 18), screens: displays) == 0, "候選窗用游標所在的螢幕")
    h.check(candidateDisplay(for: NSRect(x: 1500, y: -300, width: 1, height: 18), screens: displays) == 1 &&
            candidateDisplay(for: NSRect(x: 100, y: 100, width: 1, height: 18), screens: []) == nil, "游標在螢幕外時用最近的螢幕")

    let start = NSRect(x: 100, y: 300, width: 1, height: 18)
    h.check(candidateAnchorX(start: start, caret: NSRect(x: 148, y: 300, width: 1, height: 18), length: 6, rowWidth: 300) == 100,
            "同一行打字時候選窗不跟著游標移動")
    h.check(candidateAnchorX(start: start, caret: NSRect(x: 40, y: 280, width: 1, height: 18), length: 30, rowWidth: 300) == 40,
            "換行後候選窗回到游標位置")
    h.check(candidateAnchorX(start: start, caret: NSRect(x: 500, y: 300, width: 1, height: 18), length: 30, rowWidth: 300) == 500 - 276,
            "游標超出候選窗右端時候選窗跟上")
    h.check(candidateAnchorX(start: nil, caret: NSRect(x: 77, y: 300, width: 1, height: 18), length: 2, rowWidth: 300) == 77 &&
            candidateAnchorX(start: NSRect(x: 900, y: 300, width: 1, height: 18), caret: NSRect(x: 77, y: 300, width: 1, height: 18), length: 2, rowWidth: 300) == 77,
            "起點不可靠時以游標為準")
}

private func checkPanel(_ h: inout SmokeHarness) {
    let preferences = Preferences.shared
    let saved = (preferences.candidateSkin, preferences.glassShape)
    defer { (preferences.candidateSkin, preferences.glassShape) = saved }
    let screens = [CandidateScreen(frame: NSRect(x: 0, y: 0, width: 1440, height: 900), visibleFrame: NSRect(x: 0, y: 70, width: 1440, height: 805)),
                   CandidateScreen(frame: NSRect(x: 1440, y: 0, width: 1920, height: 1080), visibleFrame: NSRect(x: 1440, y: 0, width: 1920, height: 1055))]
    for skin in [CandidateSkin.glyph, .glass] {
        preferences.candidateSkin = skin
        let name = skin == .glyph ? "字景" : "玻璃"
        let engine = Engine(mode: .pinyin)
        for key in "shi".utf8 { engine.key(Int32(key)) }
        let controller = CandidatePanelController(engine: engine)
        let caret = NSRect(x: 400, y: 500, width: 1, height: 18)
        func lay(_ caret: NSRect) -> NSRect? { controller.layout(caret: caret, start: caret, screens: screens) }
        guard let frame = lay(caret), let panel = controller.panel, let view = controller.view else { h.check(false, "候選面板可建立"); return }
        func visible(_ frame: NSRect) -> NSRect {
            NSRect(x: frame.minX + view.margin.left, y: frame.minY + view.margin.bottom,
                   width: frame.width - view.margin.left - view.margin.right, height: frame.height - view.margin.top - view.margin.bottom)
        }
        h.check(!panel.canBecomeKey && !panel.canBecomeMain && panel.styleMask.contains(.nonactivatingPanel) && !panel.hidesOnDeactivate
                && panel.level == .popUpMenu && panel.collectionBehavior.contains([.canJoinAllSpaces, .fullScreenAuxiliary]), "\(name)：候選面板不搶鍵盤焦點，全螢幕與所有桌面都在")
        h.check(!panel.isVisible && view.acceptsFirstMouse(for: nil), "\(name)：排版不會把視窗放上螢幕，第一下點擊就能選字")
        h.check(visible(frame).maxY == caret.minY - 6 && frame.minX + view.lead == caret.minX, "\(name)：面板在游標下方，第一個候選對齊游標")
        h.check(visible(frame).width <= 720, "\(name)：寬度不超過 720")
        controller.list.open(true)
        if let open = lay(caret) {
            h.check(open.maxY == frame.maxY && open.height > frame.height && open.minX == frame.minX && open.width >= frame.width, "\(name)：展開往下長，位置不動、不變窄")
        } else { h.check(false, "展開可排版") }
        controller.hide()
        for key in "shi".utf8 { engine.key(Int32(key)) }
        engine.clear(); for key in "shi".utf8 { engine.key(Int32(key)) }
        let low = NSRect(x: 3000, y: 30, width: 1, height: 18)
        if let other = lay(low) {
            h.check(screens[1].visibleFrame.contains(visible(other)) && visible(other).minY == low.maxY + 6, "\(name)：游標在第二個螢幕底部時，面板在該螢幕並翻到上方")
            controller.list.open(true)
            h.check(lay(low).map { $0.minY == other.minY && $0.height > other.height } == true, "\(name)：游標上方展開時往上長")
        } else { h.check(false, "第二個螢幕可排版") }
        controller.hide()
    }
}

private func checkAppearance(_ h: inout SmokeHarness) {
    let preferences = Preferences.shared
    let defaults = Preferences.shared.defaults
    let saved = (preferences.glassShape, preferences.candidateTone, preferences.candidatePalette, preferences.glassStrength,
                 preferences.catGlassSkin, preferences.festivalOutfits)
    var applied = true
    for command in ["shape:cloud", "tone:dark", "palette:amber", "glass:soft", "cats:off", "festival:off"] {
        applied = applyAppearance(command) && applied
    }
    h.check(applied && preferences.glassShape == .cloud && preferences.candidateTone == .dark && preferences.candidatePalette == .amber &&
            preferences.glassStrength == .soft && !preferences.catGlassSkin && !preferences.festivalOutfits, "選單可改造型、色調、色系、玻璃、貓與節日裝扮")
    h.check(defaults.string(forKey: "glassShape") == "cloud" && defaults.string(forKey: "candidateTone") == "dark" &&
            defaults.string(forKey: "candidatePalette") == "amber" && defaults.string(forKey: "glassStrength") == "soft" &&
            defaults.object(forKey: "catGlassSkin") as? Bool == false && defaults.object(forKey: "festivalOutfits") as? Bool == false,
            "外觀設定會儲存")
    h.check(!applyAppearance("shape:star") && !applyAppearance("cats:maybe") && !applyAppearance("shape") && preferences.glassShape == .cloud,
            "無效的外觀指令不改設定")
    (preferences.glassShape, preferences.candidateTone, preferences.candidatePalette, preferences.glassStrength,
     preferences.catGlassSkin, preferences.festivalOutfits) = saved

    let hant = InterfaceText(simplified: false), hans = InterfaceText(simplified: true)
    h.check(GlassShape.allCases.map { $0.name(hant) } == ["膠囊", "波浪", "雲朵"] && GlassShape.allCases.map { $0.name(hans) } == ["胶囊", "波浪", "云朵"] &&
            CandidateTone.allCases.map { $0.name(hant) } == ["跟隨系統", "淺色", "深色"] && CandidateTone.allCases.map { $0.name(hans) } == ["跟随系统", "浅色", "深色"],
            "造型與色調有繁簡名稱")
    // White text on the Increase Contrast capsule.
    func luminance(_ color: Color) -> CGFloat {
        guard let rgb = NSColor(color).usingColorSpace(.sRGB) else { return 1 }
        func linear(_ value: CGFloat) -> CGFloat { value <= 0.04045 ? value / 12.92 : pow((value + 0.055) / 1.055, 2.4) }
        return 0.2126 * linear(rgb.redComponent) + 0.7152 * linear(rgb.greenComponent) + 0.0722 * linear(rgb.blueComponent)
    }
    h.check(CandidatePalette.allCases.allSatisfy { 1.05 / (luminance($0.contrastPill) + 0.05) >= 4.5 }, "增加對比時選中膠囊上的白字對比至少 4.5")
    h.check(CandidatePalette.allCases.allSatisfy { !$0.name(hant).isEmpty && !$0.name(hans).isEmpty } &&
            CandidatePalette.ocean.name(hans) == "海盐蓝" && GlassStrength.balanced.name(hans) == "标准", "色系與玻璃有繁簡名稱")
}

private func checkFestivals(_ h: inout SmokeHarness) {
    let preferences = Preferences.shared, zone = TimeZone(identifier: "Asia/Taipei")!
    var calendar = Calendar(identifier: .gregorian)
    calendar.timeZone = zone
    func on(_ y: Int, _ m: Int, _ d: Int) -> String? { FestivalDay.on(calendar.date(from: DateComponents(year: y, month: m, day: d, hour: 12))!, in: zone)?.id }
    h.check(on(2026, 12, 9) == nil && on(2026, 12, 10) == "christmas-2026" && on(2026, 12, 27) == "christmas-2026"
            && on(2026, 12, 28) == "home-2027" && on(2027, 1, 1) == "home-2027" && on(2027, 1, 2) == nil, "聖誕到 12/27，12/28 到 1/1 是回家")
    let day = Calendar(identifier: .gregorian).date(from: DateComponents(year: 2026, month: 12, day: 25, hour: 12))!
    let (was, skipped) = (preferences.festivalOutfits, preferences.festivalsSkipped)
    preferences.festivalsSkipped = []
    preferences.festivalOutfits = true
    let worn = preferences.wornSkin(on: day)
    preferences.festivalsSkipped = ["christmas-2026"]
    let notThisTime = preferences.wornSkin(on: day)
    preferences.festivalsSkipped = ["christmas-2025"]
    let nextYear = preferences.wornSkin(on: day)
    preferences.festivalOutfits = false
    h.check(worn == .christmas && notThisTime == preferences.candidateSkin && nextYear == .christmas
            && preferences.wornSkin(on: day) == preferences.candidateSkin, "節日自動換裝，「這次不換」只管那一年，關掉就不換")
    // The menu changes the everyday skin, whatever a festival puts over it.
    let own = preferences.candidateSkin, t = InterfaceText(simplified: false)
    preferences.festivalOutfits = true
    preferences.festivalsSkipped = []
    func skins(_ date: Date) -> (title: String, choices: [CandidateMenu.Choice]) { CandidateMenu.groups(t, preferences, on: date)[0] }
    let plain = Calendar(identifier: .gregorian).date(from: DateComponents(year: 2026, month: 11, day: 25, hour: 12))!
    for skin in [CandidateSkin.glass, .glyph] {
        let applied = applyAppearance("skin:\(skin.id)")
        h.check(applied && preferences.wornSkin(on: plain) == skin && preferences.wornSkin(on: day) == .christmas
                && preferences.defaults.string(forKey: "candidateSkin") == skin.id
                && skins(plain).title == "皮膚" && skins(day).title == "平常的皮膚"
                && skins(day).choices.filter(\.on).map(\.command) == ["skin:\(skin.id)"], "選單換成 \(skin.id)，節日那幾天仍穿節日的")
    }
    h.check(!applyAppearance("skin:christmas"), "選單只換字景和日常玻璃")
    preferences.candidateSkin = own
    (preferences.festivalOutfits, preferences.festivalsSkipped) = (was, skipped)
}

/// The glass of a closed row this wide, as the cats see it.
func candidateStage(width: CGFloat, shape: GlassShape) -> CatStage {
    let preferences = Preferences.shared, saved = preferences.glassShape
    preferences.glassShape = shape
    defer { preferences.glassShape = saved }
    var layout = CandidateLayout(size: CGSize(width: width, height: 36))
    layout.cells = [.init(item: 0, text: "", number: "", selected: true, japanese: false, frame: CGRect(x: 9, y: 4, width: width - 70, height: 28), numberX: 0, textX: 0, pawX: 0)]
    layout.arrow = CGRect(x: width - 54, y: 0, width: 24, height: 36)
    return GlassBackdrop(layout: layout, style: .current(), cats: true, day: 0, breathing: false).stage
}

/// 米米莫 and 莫莫 on the desktop bar: every arrangement keeps the cats inside the bar and off the candidates.
private func checkCats(_ h: inout SmokeHarness) {
    var clear = true, inside = true, fits = true, sized = true
    for shape in GlassShape.allCases {
        for width in stride(from: CGFloat(170), through: 620, by: 30) {
            do {
                let stage = candidateStage(width: width, shape: shape)
                let bounds = CGRect(origin: .zero, size: stage.size)
                var pool = 0
                for arrangement in CatArrangement.all {
                    guard let places = arrangement.place(on: stage) else { continue }
                    pool += 1
                    for place in places {
                        if !bounds.contains(place.visible) { inside = false }
                        if place.inFront.contains(where: { $0.intersects(stage.row) || $0.intersects(stage.arrow) }) { clear = false }
                        if place.scale > 1 || place.scale < CatArrangement.smallest { sized = false }
                    }
                }
                // A wave or cloud bar of one or two short candidates has no level stretch near its ends: no cats there.
                if (pool == 0 && width >= 230) || (shape == .capsule && pool != CatArrangement.all.count) { fits = false }
            }
        }
    }
    h.check(inside, "貓不超出候選列的範圍")
    h.check(clear, "貓的爪子不蓋住候選和展開鍵")
    h.check(sized, "貓不放大，也不小到看不清")
    h.check(fits, "膠囊造型放得下每一種位置，其他造型在 230 pt 以上至少一種")
    let preferences = Preferences.shared
    let saved = preferences.catPlacement
    h.check(applyAppearance("place:lounge") && preferences.catPlacement == "lounge" && applyAppearance("place:daily") &&
            preferences.catPlacement == CatSchedule.daily && !applyAppearance("place:nowhere"), "選單可固定貓的位置或每天換")
    preferences.catPlacement = saved
    h.check(CatArrangement.all.allSatisfy { $0.name(InterfaceText(simplified: false)) != $0.id && $0.name(InterfaceText(simplified: true)) != $0.id },
            "每一種位置有繁簡名稱")
    h.check(CatArrangement.all.allSatisfy { arrangement in
        arrangement.seats.allSatisfy { DesktopCatArt.image("\($0.cat.rawValue)_\($0.pose.asset)") != nil }
    }, "每一種位置的貓圖都在 app 裡")
}
