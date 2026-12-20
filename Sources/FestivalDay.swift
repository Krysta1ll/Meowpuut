import Foundation

/// A day on which a festival's own skin goes on by itself, whatever is worn the rest of the year (docs/FESTIVALS.md). Which
/// days those are is Core's to say (`mp_cand_festival`), for macOS, Windows and the companion app alike.
struct FestivalDay: Equatable {
    var skin: CandidateSkin
    /// The year it is named after: 2027 on the night of 31 December 2026.
    var year: Int

    /// What `festivalsSkipped` keeps when the person would rather not wear it this time.
    var id: String { "\(skin.id)-\(year)" }

    func name(_ t: InterfaceText) -> String { skin == .christmas ? t("聖誕", "圣诞") : t("回家", "回家") }

    /// The festival on the device's own date. Gregorian whatever calendar the device is set to.
    static func on(_ date: Date, in zone: TimeZone = .current) -> FestivalDay? {
        var calendar = Calendar(identifier: .gregorian)
        calendar.timeZone = zone
        let day = calendar.dateComponents([.year, .month, .day], from: date)
        var year: Int32 = 0
        switch mp_cand_festival(Int32(day.year!), UInt32(day.month!), UInt32(day.day!), &year) {
        case 1: return FestivalDay(skin: .christmas, year: Int(year))
        case 2: return FestivalDay(skin: .home, year: Int(year))
        default: return nil
        }
    }
}

extension Preferences {
    /// The skin the candidate window wears on this day: the festival's, else the person's own, 字景 while its package cannot be read.
    func wornSkin(on date: Date = Date()) -> CandidateSkin {
        guard festivalOutfits, let festival = FestivalDay.on(date), !festivalsSkipped.contains(festival.id) else {
            if case .pack(let id) = candidateSkin, SkinPack.named(id) == nil { return .glyph }
            return candidateSkin
        }
        return festival.skin
    }
}
