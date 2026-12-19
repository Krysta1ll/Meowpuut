import AppKit

func runSmokePunctuationAndGrid(_ h: inout SmokeHarness) {
    let engine = h.engine
    engine.clear(); h.type("nihao.")
    h.check(engine.takeCommit() == "你好。", "拼音標點不丟字")
    engine.clear(); engine.selectMode(.pinyin); h.type("nihao,")
    h.check(engine.takeCommit() == "你好，", "自研拼音標點不丟字")
    engine.clear(); engine.selectMode(.pinyin)
    h.check(h.physical(41, shift: true) && engine.takeCommit() == ":", "拼音 Shift 分號鍵輸入英文冒號")
    h.type("nihao")
    h.check(h.physical(41, shift: true) && engine.takeCommit() == "你好:", "拼音組字後英文冒號不丟字")
    h.type("nihao")
    h.check(engine.key(58) && engine.takeCommit() == "你好：", "拼音直接輸入中文冒號")
    engine.key(96)
    while !engine.snapshot.lastPage && !engine.snapshot.candidates.contains(";") { engine.key(0xff56) }
    if let index = engine.snapshot.candidates.firstIndex(of: ";") { engine.choose(index) }
    h.check(engine.takeCommit() == ";", "標點選單仍可輸入英文分號")
    h.check(h.physical(44) && engine.takeCommit() == "？", "拼音斜線鍵直接輸入中文問號")
    h.type("nihao")
    h.check(h.physical(44, option: true) && engine.takeCommit() == "你好/", "拼音 Option 加斜線提交中文並輸入英文斜線")
    h.check(h.physical(44, shift: true) && engine.takeCommit() == "?", "拼音 Shift 加斜線保留英文問號")
    h.type("nihao")
    h.check(h.physical(42, shift: true) && engine.takeCommit() == "你好\\", "拼音 Shift 加反斜線提交英文反斜線")
    h.type("nihao")
    h.check(h.physical(27) && engine.takeCommit() == "你好-", "拼音減號不會被誤當組字")
    h.check(h.physical(27, shift: true) && engine.takeCommit() == "_", "拼音下劃線可直接輸入")
    h.check(h.physical(39) && engine.takeCommit() == "‘", "空組字的引號可上屏")
    let digitKeys: [UInt16] = [29,18,19,20,21,23,22,26,28,25]
    var digits = ""
    for key in digitKeys { _ = h.physical(key); digits += engine.takeCommit() }
    h.check(digits == "0123456789" && engine.snapshot.preedit.isEmpty, "拼音空組字的所有數字直接上屏")
    h.type("nihao")
    h.check(h.physical(28) && engine.takeCommit() == "你好8", "拼音組字後的非選詞數字保留")
    h.type("vvvvvv")
    h.check(h.physical(18) && engine.takeCommit() == "vvvvvv1", "無候選時數字不會誤當聲調或吞字")
    h.type("woxianghekafei")
    let missingDigit = engine.snapshot.candidates.count + 1
    h.check((1...9).contains(missingDigit) && h.physical(digitKeys[missingDigit]) && engine.takeCommit() == "我想喝咖啡\(missingDigit)", "選詞位置不存在時數字不會被吞掉")
    engine.clear(); engine.selectMode(.zhuyin)
    h.check(h.physical(41, shift: true) && engine.takeCommit() == "：", "注音 Shift 分號鍵輸入中文冒號")
    h.type("su3cl3")
    h.check(h.physical(41, shift: true) && engine.takeCommit() == "你好：", "注音組字後冒號不丟字")
    h.check(h.physical(44) && engine.snapshot.input == "/" && !engine.snapshot.preedit.isEmpty, "注音斜線鍵仍輸入ㄥ")
    engine.clear(); h.type("su3cl3")
    h.check(h.physical(44, shift: true) && engine.takeCommit() == "你好？", "注音 Shift 加斜線仍輸入中文問號")
    h.type("su3cl3")
    h.check(h.physical(44, option: true) && engine.takeCommit() == "你好/", "注音 Option 加斜線直接輸入英文斜線")
    engine.key(96)
    while !engine.snapshot.lastPage && !engine.snapshot.candidates.contains("/") { engine.key(0xff56) }
    if let index = engine.snapshot.candidates.firstIndex(of: "/") { engine.choose(index) }
    h.check(engine.takeCommit() == "/", "注音標點選單可輸入英文斜線")
    engine.clear(); engine.selectMode(.pinyin); engine.key(Engine.toggleEnglishKey)
    h.check(h.physical(41, shift: true) && engine.takeCommit() == ":", "英文模式 Shift 分號鍵輸入冒號")
    h.check(h.physical(44) && engine.takeCommit() == "/" && h.physical(44, shift: true) && engine.takeCommit() == "?", "英文模式保留斜線與問號實體鍵")
    h.check(!h.physical(44, option: true), "英文模式保留系統 Option 加斜線")
    engine.key(Engine.toggleEnglishKey)
    engine.clear(); engine.selectMode(.pinyin); h.type("sushix"); engine.key(0xff08)
    h.check(engine.snapshot.candidates.contains("寿司"), "拼音輸入退格重算")
    engine.key(0xff1b); h.check(engine.snapshot.preedit.isEmpty, "Escape 取消")
    engine.clear(); engine.selectMode(.pinyin); h.type("shi")
    engine.key(0xff56); h.check(engine.snapshot.page == 1 && !engine.snapshot.candidates.isEmpty, "自研拼音翻頁")
    let selected = engine.snapshot.candidates.first ?? ""
    engine.choose(0); h.check(engine.takeCommit() == selected, "翻頁選詞索引")
    engine.clear(); engine.selectMode(.pinyin); h.type("qqqqqq")
    engine.key(0xff0d, modifiers: 1); h.check(engine.takeCommit() == "qqqqqq", "原始字母可取回")
    engine.key(Engine.toggleEnglishKey); h.type("GitHub")
    h.check(engine.english, "英文模式")
    engine.key(Engine.toggleEnglishKey)
    engine.clear(); engine.openModules(); h.type("hello"); h.check(!engine.snapshot.candidates.isEmpty, "模組候選")
    engine.clear(); engine.selectMode(.pinyin)
    var times: [Double] = []
    for word in ["sushi", "nihao", "su3cl3", "woxianghekafei", "konnichiha"] {
        engine.clear()
        for key in word.utf8 {
            let start = CFAbsoluteTimeGetCurrent(); engine.key(Int32(key)); times.append((CFAbsoluteTimeGetCurrent() - start) * 1000)
        }
    }
    times.sort(); print(String(format: "Pinyin key latency median %.2f ms / P95 %.2f ms", times[times.count / 2], times[times.count * 95 / 100]))
    h.check(Bundle.main.url(forResource: "Rime", withExtension: nil) == nil, "應用不含第三方引擎資料目錄")
}
