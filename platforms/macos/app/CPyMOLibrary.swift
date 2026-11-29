import AppKit
import CryptoKit
import CoreText
import UniformTypeIdentifiers
import SwiftUI

private struct Game: Identifiable, Hashable {
    let url: URL
    let title: String
    let credits: [String]
    var id: URL { url }
    var icon: URL? {
        ["icon.png", "icon.jpg", "icon.jpeg", "icon.bmp", "icon.webp", "system/icon.png", "system/icon.jpg", "system/icon.bmp"]
            .map { url.appendingPathComponent($0) }.first {
                guard let meta = try? $0.resourceValues(forKeys: [.isRegularFileKey, .fileSizeKey]) else { return false }
                return meta.isRegularFile == true && (meta.fileSize ?? Int.max) <= 4_000_000
            }
    }
    static func read(_ url: URL) -> Game? {
        let dir = url.resolvingSymlinksInPath().standardizedFileURL
        guard let config = try? String(contentsOf: dir.appendingPathComponent("gameconfig.txt"), encoding: .utf8) else { return nil }
        let title = config.split(whereSeparator: \.isNewline).compactMap { line -> String? in
            let fields = line.split(separator: ",", maxSplits: 1)
            guard fields.count == 2, fields[0].trimmingCharacters(in: .whitespaces).lowercased() == "gametitle" else { return nil }
            return String(fields[1]).trimmingCharacters(in: .whitespaces)
        }.first
        let lines = title?.replacingOccurrences(of: "\\r\\n", with: "\n")
            .replacingOccurrences(of: "\\n", with: "\n")
            .components(separatedBy: .newlines)
            .map { $0.trimmingCharacters(in: .whitespacesAndNewlines) }.filter { !$0.isEmpty } ?? []
        return Game(url: dir, title: lines.first ?? dir.lastPathComponent, credits: Array(lines.dropFirst()))
    }
    static func scan(_ url: URL) -> [Game] {
        if let game = read(url) { return [game] }
        let dirs = (try? FileManager.default.contentsOfDirectory(at: url, includingPropertiesForKeys: [.isDirectoryKey], options: [.skipsHiddenFiles])) ?? []
        return dirs.filter { (try? $0.resourceValues(forKeys: [.isDirectoryKey]).isDirectory) == true }.compactMap(read)
    }
}

private struct Item: Identifiable {
    let id: Int
    let url: URL
    let title: String
    let credits: [String]
    let icon: URL?
}
extension Notification.Name {
    static let openLocation = Self("CPyMO.OpenLocation")
    static let openGames = Self("CPyMO.OpenGames")
    static let searchGames = Self("CPyMO.SearchGames")
    static let toggleDetails = Self("CPyMO.ToggleDetails")
    static let startGame = Self("CPyMO.StartGame")
}

@MainActor final class MenuDelegate: NSObject, NSApplicationDelegate {
    var reopenLibrary: (() -> Void)?
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { false }
    func applicationShouldHandleReopen(_ sender: NSApplication, hasVisibleWindows: Bool) -> Bool {
        if let window = sender.windows.first(where: { $0.title == ui("游戏库") && $0.isVisible }) {
            window.makeKeyAndOrderFront(nil)
        } else if let reopenLibrary {
            reopenLibrary()
        } else {
            return true
        }
        return false
    }
    @objc func about() {
        let icon = Bundle.main.url(forResource: "CPyMO", withExtension: "icns").flatMap(NSImage.init(contentsOf:))
        let words = Bundle.main.url(forResource: "About", withExtension: "txt")
            .flatMap { try? String(contentsOf: $0, encoding: .utf8) } ?? ""
        let paragraph = NSMutableParagraphStyle()
        paragraph.alignment = .center; paragraph.lineSpacing = 5
        NSApp.orderFrontStandardAboutPanel(options: [
            .applicationName: "CPyMO", .applicationVersion: "0.4.23",
            .version: "CPyMO Aria 1.1.9", .applicationIcon: (icon ?? NSApp.applicationIconImage ?? NSImage()) as Any,
            .credits: NSAttributedString(string: ui(words.trimmingCharacters(in: .whitespacesAndNewlines)),
                attributes: [.font: NSFont.systemFont(ofSize: 12), .paragraphStyle: paragraph])
        ])
    }
    @objc private func openLocation() { NotificationCenter.default.post(name: .openLocation, object: nil) }
    @objc private func openGames() { NotificationCenter.default.post(name: .openGames, object: nil) }
    @objc private func searchGames() { NotificationCenter.default.post(name: .searchGames, object: nil) }
    @objc private func toggleDetails() { NotificationCenter.default.post(name: .toggleDetails, object: nil) }
    @objc private func startGame() { NotificationCenter.default.post(name: .startGame, object: nil) }

    private static let menuRoots: [String: [String]] = [
        "文件": ["文件", "檔案", "File", "ファイル"],
        "编辑": ["编辑", "編輯", "Edit", "編集"],
        "显示": ["显示", "顯示", "View", "表示"],
        "窗口": ["窗口", "視窗", "Window", "ウインドウ", "ウィンドウ"],
        "帮助": ["帮助", "輔助說明", "說明", "Help", "ヘルプ"],
    ]
    private static let systemLabels = ["隐藏 CPyMO", "隐藏其他应用", "全部显示", "退出 CPyMO",
        "关闭窗口", "撤销", "重做", "剪切", "复制", "粘贴", "全选", "最小化", "缩放",
        "将全部窗口置于最前", "进入全屏", "退出全屏", "填满", "居中", "填满／居中",
        "移动与调整大小", "全屏平铺", "排列", "恢复原大小", "左侧", "右侧", "上方", "下方",
        "移到屏幕左侧", "移到屏幕右侧", "将窗口拼贴到屏幕左侧", "将窗口拼贴到屏幕右侧",
        "服务", "查找", "新建窗口", "进入或退出全屏"]
    private static let systemAliases: [String: [String]] = [
        "进入全屏": ["進入全螢幕", "フルスクリーンにする"],
        "退出全屏": ["結束全螢幕", "フルスクリーンを解除"],
        "移动与调整大小": ["移動和調整大小", "移動與調整大小", "移動とサイズ変更"],
        "全屏平铺": ["全螢幕並排", "Tile Full Screen", "フルスクリーンでタイル表示"],
        "填满": ["填滿", "充滿", "画面いっぱいにする"],
        "居中": ["置中", "置於中央", "中央", "中央に配置"],
        "查找": ["尋找", "查找…", "Find…", "検索…"],
        "新建窗口": ["新增視窗", "新規ウィンドウ"],
    ]
    private static let editExtras = ["拼写和语法", "拼写与语法", "拼字和文法", "拼字與文法",
        "Spelling and Grammar", "スペルと文法", "替换", "替代", "替換", "Substitutions",
        "置換", "文本替换", "文字替換", "朗读", "朗讀", "语音", "語音", "Speech",
        "スピーチ", "読み上げ"]
    static func isUnusedEditSubmenu(_ title: String, inEditMenu: Bool, hasSubmenu: Bool) -> Bool {
        inEditMenu && hasSubmenu && editExtras.contains(title)
    }
    private static let menuActions: [String: String] = [
        "hide:": "隐藏 CPyMO", "hideOtherApplications:": "隐藏其他应用",
        "unhideAllApplications:": "全部显示", "terminate:": "退出 CPyMO",
        "performClose:": "关闭窗口", "cut:": "剪切", "copy:": "复制", "paste:": "粘贴",
        "selectAll:": "全选", "performMiniaturize:": "最小化", "performZoom:": "缩放",
        "arrangeInFront:": "将全部窗口置于最前",
    ]
    static func localizedMenuTitle(_ title: String, key: String, command: Bool,
                                   action: String?, language: String) -> String? {
        if command && key == "," { return ClientLanguage.text("设置…", in: language) }
        if command && key == "q" { return ClientLanguage.text("退出 CPyMO", in: language) }
        if let action, let token = menuActions[action] {
            return ClientLanguage.text(token, in: language)
        }
        for token in systemLabels where title == token || systemAliases[token]?.contains(title) == true ||
                ClientLanguage.tables.values.contains(where: { $0[token] == title }) {
            return ClientLanguage.text(token, in: language)
        }
        return nil
    }
    func localizeMenus(for language: String) {
        for delay in [0.0, 0.10, 0.35] {
            DispatchQueue.main.asyncAfter(deadline: .now() + delay) { [weak self] in
                guard let self, language == ClientLanguage.code,
                      let bar = NSApp?.mainMenu else { return }
                self.retitleMenuBar(bar, language: language)
            }
        }
    }
    private func retitleMenuBar(_ bar: NSMenu, language: String) {
        for (index, root) in bar.items.enumerated() {
            guard let menu = root.submenu else { continue }
            let key = index == 0 ? nil : Self.menuRoots.first(where: {
                let (token, aliases) = $0
                return aliases.contains(root.title) || aliases.contains(menu.title) ||
                    ClientLanguage.tables.values.contains { $0[token] == root.title || $0[token] == menu.title }
            })?.key
            if let key {
                let title = ClientLanguage.text(key, in: language)
                root.title = title
                menu.title = title
            }
            retitleMenuItems(menu, language: language, inEditMenu: key == "编辑")
        }
    }
    func refreshMenuTitles() {
        guard let bar = NSApp?.mainMenu else { return }
        retitleMenuBar(bar, language: ClientLanguage.code)
    }
    private func retitleMenuItems(_ menu: NSMenu, language: String, inEditMenu: Bool = false) {
        for item in menu.items where !item.isSeparatorItem {
            if Self.isUnusedEditSubmenu(item.title, inEditMenu: inEditMenu, hasSubmenu: item.hasSubmenu) {
                item.isHidden = true
                continue
            }
            if let newTitle = Self.localizedMenuTitle(item.title, key: item.keyEquivalent,
                command: item.keyEquivalentModifierMask.contains(.command),
                action: item.action.map(NSStringFromSelector), language: language) {
                item.title = newTitle
                item.submenu?.title = newTitle
            }
            if let sub = item.submenu { retitleMenuItems(sub, language: language) }
        }
    }

    private func makeMenu(_ bar: NSMenu, _ title: String) -> NSMenu {
        let item = NSMenuItem(title: title, action: nil, keyEquivalent: "")
        let submenu = NSMenu(title: title)
        item.submenu = submenu
        bar.addItem(item)
        return submenu
    }
    private func add(_ menu: NSMenu, _ title: String, _ action: Selector, _ key: String = "",
                     modifiers: NSEvent.ModifierFlags = .command, target: AnyObject? = nil) {
        let item = NSMenuItem(title: title, action: action, keyEquivalent: key)
        item.keyEquivalentModifierMask = modifiers
        item.target = target
        menu.addItem(item)
    }
    func installMenus() {
        let bar = NSMenu()
        let application = makeMenu(bar, "CPyMO")
        add(application, ui("隐藏 CPyMO"), #selector(NSApplication.hide(_:)), "h", target: NSApp)
        add(application, ui("隐藏其他应用"), #selector(NSApplication.hideOtherApplications(_:)), "h", modifiers: [.command, .option], target: NSApp)
        add(application, ui("全部显示"), #selector(NSApplication.unhideAllApplications(_:)), target: NSApp)
        application.addItem(.separator())
        add(application, ui("退出 CPyMO"), #selector(NSApplication.terminate(_:)), "q", target: NSApp)
        let file = makeMenu(bar, ui("文件"))
        add(file, ui("添加游戏…"), #selector(openGames), "o", target: self)
        add(file, ui("添加游戏目录…"), #selector(openLocation), "o", modifiers: [.command, .shift], target: self)
        add(file, ui("开始游戏"), #selector(startGame), "\r", target: self)
        file.addItem(.separator())
        add(file, ui("关闭窗口"), #selector(NSWindow.performClose(_:)), "w")
        let edit = makeMenu(bar, ui("编辑"))
        add(edit, ui("撤销"), Selector(("undo:")), "z")
        add(edit, ui("重做"), Selector(("redo:")), "z", modifiers: [.command, .shift])
        edit.addItem(.separator())
        add(edit, ui("剪切"), #selector(NSText.cut(_:)), "x")
        add(edit, ui("复制"), #selector(NSText.copy(_:)), "c")
        add(edit, ui("粘贴"), #selector(NSText.paste(_:)), "v")
        add(edit, ui("全选"), #selector(NSText.selectAll(_:)), "a")
        let view = makeMenu(bar, ui("显示"))
        add(view, ui("搜索游戏"), #selector(searchGames), "f", target: self)
        add(view, ui("显示或隐藏游戏详情"), #selector(toggleDetails), "i", modifiers: [.command, .option], target: self)
        add(view, ui("进入或退出全屏"), #selector(NSWindow.toggleFullScreen(_:)), "f", modifiers: [.command, .control])
        let window = makeMenu(bar, ui("窗口"))
        add(window, ui("最小化"), #selector(NSWindow.performMiniaturize(_:)), "m")
        add(window, ui("缩放"), #selector(NSWindow.performZoom(_:)))
        window.addItem(.separator())
        add(window, ui("将全部窗口置于最前"), #selector(NSApplication.arrangeInFront(_:)), target: NSApp)
        let help = makeMenu(bar, ui("帮助"))
        add(help, ui("关于 CPyMO"), #selector(about), target: self)
        NSApp.mainMenu = bar
        NSApp.windowsMenu = window
        NSApp.helpMenu = help
    }
}

private struct SidebarSettingsRow: View {
    let dark: Bool
    let muted: Color
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @Environment(\.accessibilityReduceTransparency) private var reduceTransparency
    @FocusState private var focused: Bool
    @StateObject private var pointer = PointerState()

    private final class PointerState: ObservableObject {
        @Published var hovered = false
    }

    var body: some View {
        let highlighted = focused || pointer.hovered
        let useGlass = !reduceTransparency
        let opacity: Double = focused ? (dark ? 0.13 : 0.09)
            : pointer.hovered ? (dark ? 0.085 : 0.055) : 0
        return SettingsLink {
            HStack(spacing: 10) {
                Image(systemName: "gearshape").foregroundStyle(muted).frame(width: 18)
                Text(ui("设置"))
            }
            .fixedSize()
            .font(.system(size: 13))
            .padding(.horizontal, 10)
            .frame(height: 34)
            .background {
                Group {
                    if useGlass {
                        Color.clear
                            .glassEffect(highlighted ? .regular : .identity, in: .rect(cornerRadius: 10))
                            .offset(x: 0.5)
                    } else {
                        RoundedRectangle(cornerRadius: 10)
                            .fill((dark ? Color.white : Color.black).opacity(opacity))
                    }
                }
                .allowsHitTesting(false)
                .accessibilityHidden(true)
            }
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .focused($focused)
        .onHover { pointer.hovered = $0 }
        .animation(reduceMotion ? nil : .easeOut(duration: 0.12), value: pointer.hovered)
        .help(ui("打开 CPyMO 设置"))
        .frame(maxWidth: .infinity, alignment: .leading)
    }
}

private struct OriginalPreview: View {
    @ObservedObject var state: PreviewState
    let delegate: MenuDelegate
    @Environment(\.openWindow) private var openWindow
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    private var selectionSlide: Animation? { reduceMotion ? nil : .easeInOut(duration: 0.17) }
    @FocusState private var searchFocused: Bool
    @FocusState private var gamesFocused: Bool
    @StateObject private var sidebarGrid = SidebarGridMotion()

    @MainActor private final class SidebarGridMotion: ObservableObject {
        var viewportWidth: CGFloat?
        @Published var transition: SidebarGridTransition?
    }

    private struct SidebarGridTransition: Hashable {
        let columns: Int
        let gap: CGFloat
        let began: ContinuousClock.Instant = .now
    }

    private struct SidebarGridSample: Hashable {
        let transition: SidebarGridTransition
        let width: Int
    }

    private func setDetailsVisible(_ visible: Bool) {
        guard visible != state.showDetails else { return }
        if state.libraryMode == .icons, let width = sidebarGrid.viewportWidth {
            let previous = sidebarGrid.transition
            let columns = previous?.columns ?? TileLayout.columns(for: width)
            let gap = previous?.gap ?? TileLayout.fittedGap(for: width, columns: columns)
            sidebarGrid.transition = SidebarGridTransition(columns: columns, gap: gap)
        }
        state.showDetails = visible
    }

    private var detailsVisibility: Binding<Bool> {
        Binding(get: { state.showDetails }, set: setDetailsVisible)
    }
    private var dark: Bool { state.effectiveScheme == .dark }
    private var paper: Color {
        dark ? Color(red: 0.136, green: 0.145, blue: 0.160) : Color(red: 0.962, green: 0.966, blue: 0.973)
    }
    private var bluePaper: Color {
        dark ? Color(red: 0.151, green: 0.185, blue: 0.248) : Color(red: 0.900, green: 0.928, blue: 0.974)
    }
    private var ink: Color {
        dark ? Color(red: 0.93, green: 0.95, blue: 0.99) : Color(red: 0.12, green: 0.16, blue: 0.23)
    }
    private var muted: Color {
        dark ? Color(red: 0.68, green: 0.73, blue: 0.81) : Color(red: 0.35, green: 0.41, blue: 0.51)
    }
    private var blue: Color {
        dark ? Color(red: 0.46, green: 0.64, blue: 0.98) : Color(red: 0.20, green: 0.39, blue: 0.89)
    }
    private var launchBlue: Color { Color(red: 0.20, green: 0.39, blue: 0.89) }
    private var rule: Color {
        dark ? Color(red: 0.24, green: 0.255, blue: 0.28) : Color(red: 0.878, green: 0.892, blue: 0.918)
    }
    private var items: [Item] {
        let base = state.visibleGames
        let q = state.query.trimmingCharacters(in: .whitespacesAndNewlines)
        let filtered = q.isEmpty ? base : base.filter { $0.title.localizedCaseInsensitiveContains(q) }
        return state.reversed ? Array(filtered.reversed()) : filtered
    }
    private var game: Item? { items.first { $0.id == state.selected } }
    private var heading: String { state.tab == 1 ? ui("最近游玩") : state.locations.first { $0.id == state.tab }?.name ?? ui("全部游戏") }

    var body: some View {
        NavigationSplitView {
            sidebar
                .navigationSplitViewColumnWidth(min: 172, ideal: 207, max: 260)
        } detail: {
            VStack(spacing: 0) {
                libraryHeading
                library
            }
            .background(paper)
            .toolbar {
                ToolbarItem(placement: .automatic) { searchBox }
                ToolbarItemGroup(placement: .primaryAction) {
                    Button { state.choose(.game) } label: { Label(ui("添加游戏"), systemImage: "plus") }
                        .help(ui("添加游戏"))
                    appearanceMenu
                    Button { setDetailsVisible(!state.showDetails) } label: { Label(ui("游戏详情"), systemImage: "sidebar.right") }
                        .help(ui("显示或隐藏游戏详情"))
                }
            }
        }
        .inspector(isPresented: detailsVisibility) {
            inspector.inspectorColumnWidth(min: 228, ideal: 268, max: 345)
        }
        .foregroundStyle(ink)
        .environment(\.locale, Locale(identifier: ClientLanguage.code))
                .environment(\.colorScheme, state.effectiveScheme)
        .preferredColorScheme(state.effectiveScheme)
        .background(WindowAppearanceLink(state: state).accessibilityHidden(true))
        .onChange(of: state.tab) { _,_ in reconcile() }
        .onChange(of: state.query) { _,_ in reconcile() }
        .onChange(of: state.games.map(\.id)) { _,_ in reconcile() }
        .onAppear {
            delegate.reopenLibrary = { openWindow(id: "library") }
            state.refresh()
            let args = CommandLine.arguments
            if let i = args.firstIndex(of: "--test-client"), args.count > i + 2 {
                state.testClient(root: URL(fileURLWithPath: args[i + 1]), out: args[i + 2])
            }
        }
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didBecomeActiveNotification)) { _ in state.refresh() }
        .onReceive(NotificationCenter.default.publisher(for: .openGames)) { _ in state.choose(.game) }
        .onReceive(NotificationCenter.default.publisher(for: .openLocation)) { _ in state.choose(.location) }
        .onReceive(NotificationCenter.default.publisher(for: .searchGames)) { _ in searchFocused = true }
        .onReceive(NotificationCenter.default.publisher(for: .toggleDetails)) { _ in setDetailsVisible(!state.showDetails) }
        .onReceive(NotificationCenter.default.publisher(for: .startGame)) { _ in
            if let game, !searchFocused { state.play(game) }
        }
        .alert("CPyMO", isPresented: Binding(get: { state.message != nil }, set: { if !$0 { state.message = nil } })) {
            Button(ui("好")) { state.message = nil }
        } message: { Text(state.message ?? "") }

    }
    private func reconcile() { if game == nil { state.selected = items.first?.id ?? 0 } }
    private var sidebar: some View {
        VStack(alignment: .leading, spacing: 0) {
            WordmarkBrandRow(ink: ink)
                .padding(.top, 15).padding(.bottom, 25)
            sidebarHeading(ui("浏览"))
            tab(ui("全部游戏"), "gamecontroller", 0, count: state.games.count)
            tab(ui("最近游玩"), "clock", 1)
            HStack {
                sidebarHeading(ui("位置")).padding(.bottom, -8)
                Spacer()
                Button { state.choose(.location) } label: {
                    Image(systemName: "plus").font(.system(size: 11, weight: .semibold))
                        .foregroundStyle(muted).frame(width: 24, height: 24)
                        .contentShape(Rectangle())
                }.buttonStyle(.plain).help(ui("添加游戏目录")).accessibilityLabel(ui("添加游戏目录"))
            }.padding(.top, 22).padding(.trailing, 1).padding(.bottom, 4)
            ForEach(state.locations) { location in
                tab(location.online ? location.name : location.name + ui("（暂不可用）"), "folder", location.id)
                    .help(location.url.path)
                    .contextMenu {
                        Button(ui("在 Finder 中显示")) { NSWorkspace.shared.activateFileViewerSelecting([location.url]) }
                            .disabled(!location.online)
                        Button(ui("移除游戏目录"), role: .destructive) { state.removeLocation(location) }
                    }
            }
            Spacer(minLength: 12)
            SidebarSettingsRow(dark: dark, muted: muted)
            .padding(.bottom, 11)
        }
        .backgroundPreferenceValue(SelectionFrames.self) {
            selectionTrack($0, selected: state.tab, radius: 10, fill: 0.115, tint: 0.17)
        }
        .padding(.horizontal, 15)
        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
    }
    private func sidebarHeading(_ title: String) -> some View {
        Text(title).font(.system(size: 11, weight: .semibold)).foregroundStyle(muted)
            .padding(.leading, 9).padding(.bottom, 8)
    }
    private func tab(_ title: String, _ symbol: String, _ id: Int, count: Int? = nil) -> some View {
        let active = state.tab == id
        return Button { state.tab = id } label: {
            HStack(spacing: 10) {
                Image(systemName: symbol).foregroundStyle(blue).frame(width: 18)
                Text(title).fontWeight(active ? .semibold : .regular).lineLimit(1)
                Spacer(minLength: 4)
                if let count { Text(String(count)).font(.caption).foregroundStyle(muted) }
            }.font(.system(size: 14)).padding(.horizontal, 10).frame(height: 37)
                .contentShape(Rectangle())
        }.buttonStyle(.plain)
         .anchorPreference(key: SelectionFrames.self, value: .bounds) { [id: $0] }
         .accessibilityAddTraits(active ? .isSelected : [])
    }
    private func selectionTrack(_ anchors: [Int: Anchor<CGRect>], selected: Int,
                                radius: CGFloat, fill: Double, tint: Double) -> some View {
        GeometryReader { geo in
            if let anchor = anchors[selected] {
                let target = geo[anchor]
                RoundedRectangle(cornerRadius: radius).fill(blue.opacity(fill))
                    .glassEffect(state.glass ? .regular.tint(blue.opacity(tint)) : .identity,
                                 in: .rect(cornerRadius: radius))
                    .frame(width: target.width, height: target.height)
                    .modifier(HighlightTravel(x: target.midX, y: target.midY))
                    .animation(selectionSlide, value: selected)
            }
        }
        .allowsHitTesting(false)
        .accessibilityHidden(true)
    }

    private var libraryHeading: some View {
        VStack(alignment: .leading, spacing: 2) {
            Text(heading).font(.system(size: 25, weight: .semibold)).lineLimit(1)
                .accessibilityAddTraits(.isHeader)
            Text(items.count == 1 ? ui("共 1 款") : String(format: ui("共 %lld 款"), Int64(items.count))).font(.system(size: 12)).foregroundStyle(muted)
        }.frame(maxWidth: .infinity, alignment: .leading)
            .padding(.leading, 16).padding(.top, 10).padding(.bottom, 3)
    }
    private var searchBox: some View {
        HStack(spacing: 7) {
            Image(systemName: "magnifyingglass").foregroundStyle(.secondary)
            TextField(ui("搜索游戏"), text: $state.query)
                .textFieldStyle(.plain)
                .focused($searchFocused)
                .accessibilityLabel(ui("搜索游戏"))
            if !state.query.isEmpty {
                Button(ui("清除搜索"), systemImage: "xmark.circle.fill") { state.query = "" }
                    .labelStyle(.iconOnly).buttonStyle(.plain)
            }
        }
        .padding(.horizontal, 9).frame(width: 144, height: 26)
        .help(ClientLanguage.searchHelp(in: ClientLanguage.code))
    }
    private var appearanceMenu: some View {
        Menu {
            ForEach(PreviewAppearance.allCases) { option in
                Toggle(ui(option.rawValue), isOn: Binding(
                    get: { state.appearance == option },
                    set: { _ in state.setAppearance(option) }
                ))
            }
        } label: {
            Label(ui("外观"), systemImage: state.appearance.icon)
        }.menuIndicator(.hidden)
            .accessibilityLabel(String(format: ui("外观：%@"), ui(state.appearance.rawValue))).help(String(format: ui("外观：%@"), ui(state.appearance.rawValue)))
    }
    private var library: some View {
        VStack(alignment: .leading, spacing: 0) {
            if items.isEmpty {
                if !state.query.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
                    ContentUnavailableView(ui("没有找到匹配的游戏"), systemImage: "magnifyingglass")
                        .frame(maxWidth: .infinity, maxHeight: .infinity)
                } else if state.games.isEmpty && state.tab == 0 {
                    emptyLibrary
                } else {
                    ContentUnavailableView(state.tab == 1 ? ui("还没有游玩记录") :
                                            (state.locations.first { $0.id == state.tab }?.online == false ? ui("游戏目录暂不可用") : ui("这个目录没有游戏")),
                                           systemImage: state.tab == 1 ? "clock" : "folder")
                        .frame(maxWidth: .infinity, maxHeight: .infinity)
                }
            } else {
                HStack(spacing: 12) {
                    if state.libraryMode == .list { Text(ui("游戏")).padding(.leading, 46) }
                    Spacer()
                    Button { state.reversed.toggle() } label: {
                        HStack(spacing: 5) {
                            Text(ui("上次游玩"))
                            Image(systemName: state.reversed ? "chevron.up" : "chevron.down")
                                .font(.system(size: 8, weight: .semibold))
                        }
                    }.buttonStyle(.plain).help(ui("按上次游玩排序"))
                    LibraryDisplaySwitch(selection: state.libraryMode, accent: blue, dark: dark) { mode in
                        if state.libraryMode != mode {
                            state.setLibraryMode(mode)
                            if !searchFocused { gamesFocused = true }
                        }
                    }

                }.font(.system(size: 11, weight: .semibold)).foregroundStyle(muted)
                    .padding(.horizontal, 15).padding(.top, 10).padding(.bottom, 6)
                gameViewport

            }
            if !items.isEmpty {
                Label(ui("双击游戏即可开始"), systemImage: "cursorarrow.click.2")
                    .font(.system(size: 11)).foregroundStyle(muted)
                    .padding(.leading, 15).padding(.vertical, 11)
            }
        }.padding(.leading, 8).padding(.trailing, 16)
    }
    private var gameViewport: some View {
        GeometryReader { geo in
            let naturalColumns = TileLayout.columns(for: geo.size.width)
            let cols = sidebarGrid.transition?.columns ?? naturalColumns
            let gap = sidebarGrid.transition?.gap ?? TileLayout.fittedGap(for: geo.size.width, columns: cols)
            let sample = sidebarGrid.transition.map {
                SidebarGridSample(transition: $0, width: Int(geo.size.width.rounded()))
            }
            ScrollViewReader { proxy in
                ScrollView {
                    if state.libraryMode == .list {
                        VStack(spacing: 5) {
                            ForEach(items) { row($0).id($0.id) }
                        }
                        .backgroundPreferenceValue(SelectionFrames.self) {
                            selectionTrack($0, selected: state.selected, radius: 11, fill: 0.10, tint: 0.15)
                        }
                        .padding(.vertical, 2)
                    } else {
                        FittedIconGrid(columns: cols, gap: gap) {
                            ForEach(items) { tile($0).id($0.id) }
                        }
                        .backgroundPreferenceValue(SelectionFrames.self) {
                            selectionTrack($0, selected: state.selected, radius: 12, fill: 0.10, tint: 0.15)
                        }
                        .padding(.horizontal, TileLayout.horizontalInset).padding(.vertical, 5)
                            .frame(minWidth: 0, maxWidth: .infinity, alignment: .leading)
                    }
                }
                .onGeometryChange(for: CGFloat.self) { $0.size.width } action: {
                    sidebarGrid.viewportWidth = $0
                }
                .task(id: sample) {
                    guard let sample else { return }
                    // The native inspector lays out several widths during its animation.
                    // Wait for the width to settle before changing the number of columns.
                    let minimum = sample.transition.began.advanced(by: .milliseconds(320))
                    let quiet = ContinuousClock.now.advanced(by: .milliseconds(95))
                    do { try await Task.sleep(until: max(minimum, quiet), clock: .continuous) }
                    catch { return }
                    guard !Task.isCancelled, sidebarGrid.transition == sample.transition else { return }
                    withAnimation(reduceMotion ? nil : .easeInOut(duration: 0.18)) { sidebarGrid.transition = nil }
                }
                .focusable().focusEffectDisabled()
                .focused($gamesFocused)
                .defaultFocus($gamesFocused, true)
                .onMoveCommand { direction in
                    guard !searchFocused,
                          let next = TileLayout.move(items.map(\.id), from: state.selected,
                                                     direction: direction, columns: cols, mode: state.libraryMode) else { return }
                    state.selected = next
                    proxy.scrollTo(next)
                }
                .onDisappear {
                    sidebarGrid.viewportWidth = nil
                    sidebarGrid.transition = nil
                }
                .onChange(of: state.libraryMode) { _, mode in
                    if mode == .list { sidebarGrid.transition = nil }
                    DispatchQueue.main.async { proxy.scrollTo(state.selected) }
                }
            }
        }
    }

    private func tile(_ item: Item) -> some View {
        let active = state.selected == item.id
        return VStack(spacing: 7) {
            artwork(item, size: 52)
            Text(item.title)
                .font(.system(size: 12, weight: active ? .semibold : .regular))
                .lineLimit(1).truncationMode(.tail)
                .frame(maxWidth: .infinity)
        }.padding(.horizontal, 7)
            .frame(width: TileLayout.cellWidth, height: 104)
            .anchorPreference(key: SelectionFrames.self, value: .bounds) { [item.id: $0] }
            .contentShape(.rect(cornerRadius: 12))
            .onTapGesture(count: 2) { state.selected = item.id; state.play(item) }
            .onTapGesture { state.selected = item.id; gamesFocused = true }
            .help(item.title)
            .accessibilityAddTraits(active ? [.isSelected, .isButton] : .isButton)
            .accessibilityAction { state.selected = item.id }
    }

    private var emptyLibrary: some View {
        VStack(spacing: 13) {
            Image(systemName: "gamecontroller").font(.system(size: 35, weight: .regular))
                .foregroundStyle(blue)
            Text(ui("游戏库还是空的")).font(.title2.weight(.semibold))
            Text(ui("先添加一款游戏，或者把存放多款游戏的目录加进来。"))
                .font(.callout).foregroundStyle(muted)
                .multilineTextAlignment(.center)
            HStack(spacing: 10) {
                Button { state.choose(.game) } label: { Label(ui("添加游戏"), systemImage: "plus") }
                    .buttonStyle(.glassProminent).tint(launchBlue)
                Button { state.choose(.location) } label: { Label(ui("添加游戏目录"), systemImage: "folder.badge.plus") }
                    .buttonStyle(.glass)
            }.padding(.top, 3)
        }.padding(22).frame(maxWidth: .infinity, maxHeight: .infinity)
    }

    private func row(_ item: Item) -> some View {
        let active = state.selected == item.id
        return HStack(spacing: 13) {
            artwork(item, size: 32)
            Text(item.title).font(.system(size: 15, weight: active ? .semibold : .regular)).lineLimit(1)
            Spacer()
            Text(state.lastPlayed(item)).font(.caption).foregroundStyle(muted)
        }
        .padding(.leading, 15).padding(.trailing, 19).frame(height: 55)
        .anchorPreference(key: SelectionFrames.self, value: .bounds) { [item.id: $0] }
        .overlay(alignment: .leading) {
            if active { Capsule().fill(blue.opacity(0.76)).frame(width: 3, height: 21).padding(.leading, 5) }
        }
        .overlay(alignment: .bottom) {
            if !active { rule.opacity(0.57).frame(height: 1).padding(.leading, 55).padding(.trailing, 12) }
        }
        .contentShape(Rectangle())
        .onTapGesture(count: 2) { state.selected = item.id; state.play(item) }
        .onTapGesture { state.selected = item.id; gamesFocused = true }
        .accessibilityAddTraits(active ? .isSelected : [])
        .accessibilityAction { state.selected = item.id }
    }
    private var inspector: some View {
        VStack(alignment: .leading, spacing: 0) {
            HStack {
                Text(ui("游戏详情")).font(.system(size: 13, weight: .semibold)).foregroundStyle(muted)
                Spacer()
                if let game {
                    Menu {
                        Button(ui("在 Finder 中显示")) { NSWorkspace.shared.activateFileViewerSelecting([game.url]) }
                        Button(ui("从游戏库移除"), role: .destructive) {
                            state.removeGame(game); reconcile()
                        }
                    } label: { Image(systemName: "ellipsis").frame(width: 21, height: 18) }
                    .menuStyle(.borderlessButton).menuIndicator(.hidden)
                    .padding(.horizontal, 5).padding(.vertical, 6)
                    .background(.white.opacity(dark ? 0.06 : 0.45), in: Capsule())
                    .glassEffect(state.glass ? .regular.interactive() : .identity)
                    .accessibilityLabel(ui("更多操作"))
                }
            }.padding(.bottom, 20)
            if let game {
                HStack(spacing: 11) {
                    artwork(game, size: 48)
                    Text(game.title).font(.system(size: 22, weight: .semibold))
                        .fixedSize(horizontal: false, vertical: true)
                        .help(game.title)
                }.padding(.bottom, 20)
                rule.frame(height: 1).modifier(InspectorEdgeAlignment()).padding(.bottom, 17)
                metadata(ui("文件夹"), game.url.lastPathComponent).help(game.url.path)
                ForEach(Array(game.credits.prefix(2).enumerated()), id: \.offset) { item in
                    Text(item.element).font(.caption).foregroundStyle(muted).padding(.top, 5)
                }
                metadata(ui("上次游玩"), state.lastPlayed(game)).padding(.top, 16)
                Spacer(minLength: 12)
                rule.frame(height: 1).modifier(InspectorEdgeAlignment()).padding(.bottom, 17)
                Button { state.play(game) } label: {
                    HStack(spacing: 8) {
                        Image(systemName: "play.fill").font(.system(size: 12, weight: .semibold))
                        Text(state.isPlaying ? ui("游戏运行中") : ui("开始游戏")).font(.system(size: 15, weight: .semibold))
                    }.frame(maxWidth: .infinity).frame(height: 34)
                }.buttonStyle(.glassProminent).tint(launchBlue).disabled(state.isPlaying || searchFocused)
                  .keyboardShortcut(.return, modifiers: [])
                  .modifier(InspectorEdgeAlignment())
                  .padding(.bottom, 16)
            } else {
                Text(ui("选择一个游戏查看详情")).font(.callout).foregroundStyle(muted)
                Spacer()
            }
        }.padding(.top, 16).padding(.leading, 20).padding(.trailing, 14)
    }
    private func metadata(_ label: String, _ value: String) -> some View {
        VStack(alignment: .leading, spacing: 7) {
            Text(label).font(.caption).foregroundStyle(muted)
            Text(value).font(.system(size: 13)).lineLimit(2)
        }
    }
    private func artwork(_ item: Item, size: CGFloat) -> some View {
        Group {
            if let url = item.icon, let art = LibraryImages.gameIcon(at: url) {
                Image(nsImage: art).resizable().interpolation(.none).scaledToFit()
            } else {
                Image(systemName: "gamecontroller").foregroundStyle(muted)
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
                    .background(.quaternary, in: RoundedRectangle(cornerRadius: size * 0.19))
            }
        }.frame(width: size, height: size).clipShape(.rect(cornerRadius: size * 0.19))
         .accessibilityHidden(true)
    }
}

private func adjacentID(_ ids: [Int], selected: Int, down: Bool) -> Int? {
    guard !ids.isEmpty else { return nil }
    guard let i = ids.firstIndex(of: selected) else { return down ? ids.first : ids.last }
    return ids[min(ids.count - 1, max(0, i + (down ? 1 : -1)))]
}

// Vector paths generated from the the bundled vector master.
private struct VectorWordmark: View {
    let ink: Color
    private static let strokes: [(Path, CGFloat)] = [
        (Path { path in
            path.move(to: CGPoint(x: 18.14, y: 2.07))
            path.addCurve(to: CGPoint(x: 10.51, y: 1.35), control1: CGPoint(x: 15.96, y: 1.5), control2: CGPoint(x: 13.28, y: 1.12))
            path.addCurve(to: CGPoint(x: 1.19, y: 10.22), control1: CGPoint(x: 5.03, y: 1.25), control2: CGPoint(x: 1.29, y: 5.18))
            path.addCurve(to: CGPoint(x: 10.33, y: 19.33), control1: CGPoint(x: 1.12, y: 16.31), control2: CGPoint(x: 5.9, y: 19.59))
            path.addCurve(to: CGPoint(x: 18.08, y: 18.49), control1: CGPoint(x: 13.47, y: 19.5), control2: CGPoint(x: 16.32, y: 19.26))
        }, 2.320),
        (Path { path in
            path.move(to: CGPoint(x: 24.04, y: 19.6))
            path.addLine(to: CGPoint(x: 24.04, y: 3.23))
            path.addQuadCurve(to: CGPoint(x: 26.33, y: 1.37), control: CGPoint(x: 24.44, y: 1.51))
            path.addLine(to: CGPoint(x: 32.39, y: 1.37))
            path.addCurve(to: CGPoint(x: 38.64, y: 6.84), control1: CGPoint(x: 36.18, y: 1.2), control2: CGPoint(x: 38.26, y: 3.12))
            path.addCurve(to: CGPoint(x: 33.03, y: 12.33), control1: CGPoint(x: 38.45, y: 10.69), control2: CGPoint(x: 35.99, y: 12.28))
            path.addLine(to: CGPoint(x: 24.04, y: 12.33))
        }, 2.240),
        (Path { path in
            path.move(to: CGPoint(x: 43.5, y: 8.39))
            path.addLine(to: CGPoint(x: 43.5, y: 12.15))
            path.addCurve(to: CGPoint(x: 49.58, y: 17.8), control1: CGPoint(x: 43.8, y: 15.65), control2: CGPoint(x: 45.8, y: 17.68))
            path.addCurve(to: CGPoint(x: 55.32, y: 12.73), control1: CGPoint(x: 52.93, y: 17.35), control2: CGPoint(x: 55.58, y: 15.59))
            path.move(to: CGPoint(x: 55.3, y: 8.18))
            path.addLine(to: CGPoint(x: 55.3, y: 20.06))
            path.addCurve(to: CGPoint(x: 49.26, y: 25.74), control1: CGPoint(x: 54.81, y: 23.68), control2: CGPoint(x: 52.78, y: 25.54))
            path.addCurve(to: CGPoint(x: 44.96, y: 23.39), control1: CGPoint(x: 46.74, y: 25.45), control2: CGPoint(x: 45.59, y: 24.42))
        }, 2.460),
        (Path { path in
            path.move(to: CGPoint(x: 59.97, y: 19.26))
            path.addLine(to: CGPoint(x: 63.86, y: 2.58))
            path.addQuadCurve(to: CGPoint(x: 65.39, y: 1.95), control: CGPoint(x: 64.45, y: 1.11))
            path.addLine(to: CGPoint(x: 72.18, y: 18.65))
            path.addLine(to: CGPoint(x: 80.49, y: 2.24))
            path.addQuadCurve(to: CGPoint(x: 82.32, y: 2.77), control: CGPoint(x: 81.47, y: 0.91))
            path.addLine(to: CGPoint(x: 84.23, y: 19.31))
        }, 2.330),
        (Path { path in
            path.move(to: CGPoint(x: 106.72, y: 10.45))
            path.addCurve(to: CGPoint(x: 97.49, y: 19.43), control1: CGPoint(x: 106.72, y: 15.21), control2: CGPoint(x: 102.75, y: 19.43))
            path.addCurve(to: CGPoint(x: 88.43, y: 10.2), control1: CGPoint(x: 92.46, y: 19.31), control2: CGPoint(x: 88.43, y: 15.56))
            path.addCurve(to: CGPoint(x: 97.57, y: 1.26), control1: CGPoint(x: 88.43, y: 5.34), control2: CGPoint(x: 92.49, y: 1.39))
            path.addCurve(to: CGPoint(x: 106.72, y: 10.45), control1: CGPoint(x: 103.1, y: 1.27), control2: CGPoint(x: 106.72, y: 5.4))
            path.closeSubpath()
        }, 2.290)
    ]

    var body: some View {
        Canvas { context, size in
            let scale = min(size.width / 108, size.height / 27)
            context.translateBy(x: (size.width - 108 * scale) / 2, y: (size.height - 27 * scale) / 2)
            context.scaleBy(x: scale, y: scale)
            context.clip(to: Path(CGRect(x: 0, y: 0, width: 108, height: 27)))
            for (path, weight) in Self.strokes {
                context.stroke(path, with: .color(ink), style: StrokeStyle(lineWidth: weight, lineCap: .round, lineJoin: .round))
            }
        }
        .accessibilityLabel("CPyMO")
    }
}

private struct WordmarkBrandRow: View {
    let ink: Color
    var body: some View {
        HStack(spacing: 9) {
            Image(nsImage: NSApp.applicationIconImage).resizable().scaledToFit().frame(width: 44, height: 44)
            VectorWordmark(ink: ink).frame(width: 64, height: 22).offset(y: 1)
        }
    }
}

@MainActor private enum LibraryImages {
    private static let icons: NSCache<NSString, NSImage> = {
        let cache = NSCache<NSString, NSImage>()
        cache.countLimit = 256
        return cache
    }()
    static func gameIcon(at url: URL) -> NSImage? {
        guard let meta = try? url.resourceValues(forKeys: [.contentModificationDateKey, .fileSizeKey]) else {
            return nil
        }
        let stamp = meta.contentModificationDate?.timeIntervalSinceReferenceDate ?? 0
        let key = "\(url.path)|\(stamp)|\(meta.fileSize ?? 0)" as NSString
        if let cached = icons.object(forKey: key) { return cached }
        guard let image = NSImage(contentsOf: url) else { return nil }
        icons.setObject(image, forKey: key)
        return image
    }
}

private struct InspectorEdgeAlignment: ViewModifier {
    func body(content: Content) -> some View {
        // The inspector's text keeps its 20/14 inset. Rules and button use 17/17.
        content.padding(.leading, -3).padding(.trailing, 3)
    }
}

private struct ToolSurface: ViewModifier {
    let dark: Bool
    let active: Bool
    let interactive: Bool
    func body(content: Content) -> some View {
        content
            .background(.white.opacity(dark ? 0.07 : 0.50), in: Capsule())
            .glassEffect(active ? (interactive ? .regular.interactive() : .regular) : .identity, in: .capsule)
    }
}

private enum PreviewAppearance: String, CaseIterable, Identifiable {
    case system = "跟随系统", light = "浅色", dark = "深色"
    static let defaultsKey = "libraryAppearance"
    var defaultsValue: String {
        switch self { case .system: "system"; case .light: "light"; case .dark: "dark" }
    }
    static func fromDefaults(_ value: String?) -> Self {
        switch value { case "light": .light; case "dark": .dark; default: .system }
    }
    var id: Self { self }
    var scheme: ColorScheme? {
        switch self { case .system: nil; case .light: .light; case .dark: .dark }
    }
    var icon: String {
        switch self { case .system: "circle.lefthalf.filled"; case .light: "sun.max"; case .dark: "moon" }
    }
}

private enum LibraryMode: String, Hashable {
    case list, icons
}
private struct LibraryDisplaySwitch: View {
    let selection: LibraryMode
    let accent: Color
    let dark: Bool
    let choose: (LibraryMode) -> Void

    private static let segment: CGFloat = 33
    private static let inset: CGFloat = 2
    private static let height: CGFloat = 26
    private static let snap = Animation.spring(response: 0.29, dampingFraction: 0.72)
    @StateObject private var motion = SwitchMotion()

    static func position(at x: CGFloat) -> CGFloat {
        min(segment, max(0, x - inset - segment / 2))
    }
    static func destination(at x: CGFloat) -> LibraryMode {
        x < inset + segment ? .list : .icons
    }

    var body: some View {
        let resting = selection == .list ? 0 : Self.segment
        ZStack(alignment: .leading) {
                Capsule().fill(.primary.opacity(dark ? 0.085 : 0.065))
                Capsule().strokeBorder(.primary.opacity(dark ? 0.12 : 0.07), lineWidth: 1)
                GlassEffectContainer(spacing: 0) {
                    Capsule()
                    .fill(accent.opacity(motion.position == nil ? 0.09 : 0.16))
                    .frame(width: Self.segment, height: Self.height - Self.inset * 2)
                    .glassEffect(.regular.tint(accent.opacity(0.21)).interactive(), in: .capsule)
                    .scaleEffect(motion.position == nil ? 1 : 1.07)
                    .offset(x: Self.inset + (motion.position ?? resting))
                    .animation(Self.snap, value: selection)
                    .animation(Self.snap, value: motion.position == nil)
                    .frame(width: Self.segment * 2 + Self.inset * 2, height: Self.height, alignment: .leading)
                }
                .allowsHitTesting(false).accessibilityHidden(true)
                // Keep actionable symbols above, outside the glass compositing container.
                HStack(spacing: 0) {
                    control(.list, ui("列表"), "list.bullet")
                    control(.icons, ui("图标"), "square.grid.2x2")
                }.padding(.horizontal, Self.inset).zIndex(1)
        }
            .frame(width: Self.segment * 2 + Self.inset * 2, height: Self.height)
            .contentShape(Capsule())
            .coordinateSpace(name: "CPyMO.LibraryDisplaySwitch")
            .simultaneousGesture(
                DragGesture(minimumDistance: 4, coordinateSpace: .named("CPyMO.LibraryDisplaySwitch"))
                    .onChanged { gesture in
                        motion.wasDragged = true
                        motion.position = Self.position(at: gesture.location.x)
                    }
                    .onEnded { gesture in
                        let next = Self.destination(at: gesture.location.x)
                        choose(next)
                        motion.position = nil
                        DispatchQueue.main.async { motion.wasDragged = false }
                    }
            )
            .accessibilityElement(children: .contain)
            .accessibilityLabel(ui("游戏显示方式"))
            .help(ui("点击或拖动切换列表与图标"))
    }
    private func control(_ mode: LibraryMode, _ title: String, _ icon: String) -> some View {
        Button {
            guard !motion.wasDragged else { return }
            choose(mode)
        } label: {
            Image(systemName: icon)
                .font(.system(size: 12, weight: selection == mode ? .semibold : .medium))
                .foregroundStyle(selection == mode
                    ? (dark ? Color.white : Color(red: 0.10, green: 0.16, blue: 0.30))
                    : Color.primary.opacity(0.69))
                .frame(width: Self.segment, height: Self.height)
                .contentShape(Rectangle())
        }.buttonStyle(.plain)
            .accessibilityLabel(title)
            .accessibilityAddTraits(selection == mode ? .isSelected : [])
    }
}
@MainActor private final class SwitchMotion: ObservableObject {
    @Published var position: CGFloat?
    var wasDragged = false
}
private struct FittedIconGrid<Content: View>: View, Animatable {
    let columns: Int
    var gap: CGFloat
    @ViewBuilder let content: Content

    var animatableData: CGFloat {
        get { gap }
        set { gap = newValue }
    }

    var body: some View {
        LazyVGrid(columns: Array(repeating: GridItem(.fixed(TileLayout.cellWidth), spacing: gap), count: columns),
                  alignment: .leading, spacing: 10) { content }
    }
}

private enum TileLayout {
    static let cellWidth: CGFloat = 106
    static let gap: CGFloat = 10
    static let horizontalInset: CGFloat = 14

    static func columns(for width: CGFloat) -> Int {
        max(1, Int((max(0, width - 2 * horizontalInset) + gap) / (cellWidth + gap)))
    }
    static func fittedGap(for width: CGFloat, columns: Int) -> CGFloat {
        guard columns > 1 else { return gap }
        return max(gap, (width - 2 * horizontalInset - CGFloat(columns) * cellWidth) / CGFloat(columns - 1))
    }

    static func move(_ ids: [Int], from selected: Int, direction: MoveCommandDirection,
                     columns: Int, mode: LibraryMode) -> Int? {
        if mode == .list {
            guard direction == .up || direction == .down else { return nil }
            return adjacentID(ids, selected: selected, down: direction == .down)
        }
        guard !ids.isEmpty else { return nil }
        guard let i = ids.firstIndex(of: selected) else { return ids.first }
        let c = max(1, columns)
        let next: Int
        switch direction {
        case .left: next = max(0, i - 1)
        case .right: next = min(ids.count - 1, i + 1)
        case .up: next = i >= c ? i - c : i
        case .down: next = (i / c + 1) * c < ids.count ? min(i + c, ids.count - 1) : i
        @unknown default: return nil
        }
        return ids[next]
    }
}

private enum ImportKind: String, Identifiable {
    case game = "添加游戏", location = "添加游戏目录"
    var id: Self { self }
}

private struct PreviewLocation: Identifiable {
    let id: Int
    let url: URL
    let online: Bool
    var name: String { url.lastPathComponent }
}

@MainActor private final class PreviewState: ObservableObject {
    @Published private(set) var games: [Item] = []
    @Published private(set) var locations: [PreviewLocation] = []
    @Published private(set) var isPlaying = false
    @Published var message: String?
    var recent: [String: Date] = [:]
    private var manual: Set<URL> = []
    private var roots: Set<URL> = []
    private var ignored: Set<URL> = []
    private var visibleAtRoot: [Int: Set<URL>] = [:]
    private var snapshotAtRoot: [URL: [Item]] = [:]
    private var stableIDs: [URL: Int] = [:]
    private var nextID = 3
    private let defaults: UserDefaults?
    @Published private(set) var libraryMode: LibraryMode = .list
    func setLibraryMode(_ mode: LibraryMode) {
        libraryMode = mode
        defaults?.set(mode.rawValue, forKey: "libraryDisplayMode")
    }
    private var running: NSRunningApplication?
    private var runningObserver: NSKeyValueObservation?

    init(defaults: UserDefaults? = .standard) {
        self.defaults = defaults
        appearance = PreviewAppearance.fromDefaults(defaults?.string(forKey: PreviewAppearance.defaultsKey))
        libraryMode = defaults?.string(forKey: "libraryDisplayMode").flatMap(LibraryMode.init(rawValue:)) ?? .list
        #if CPYMO_DEMO
        if let demo = Bundle.main.resourceURL?.appendingPathComponent("DemoLibrary") { roots = [demo] }
        return
        #endif
        let previous = defaults == nil ? nil : UserDefaults(suiteName: "local.cpymo.macos.library.preview")
        let earlier = defaults == nil ? nil : UserDefaults(suiteName: "local.cpymo.macos.library")
        func stored(_ key: String) -> Set<URL> {
            Set((defaults?.stringArray(forKey: key) ?? []).map { Self.canonical(URL(fileURLWithPath: $0)) })
        }
        manual = stored("manualGamePaths"); roots = stored("libraryDirectories"); ignored = stored("ignoredGamePaths")
        if let defaults, defaults.object(forKey: "manualGamePaths") == nil {
            let paths = previous?.string(forKey: "paths") ?? earlier?.string(forKey: "paths") ?? defaults.string(forKey: "paths") ?? ""
            if let old = try? JSONDecoder().decode([URL].self, from: Data(paths.utf8)) {
                manual = Set(old.map(Self.canonical))
            }
        }
        recent = (defaults?.data(forKey: "recents") ?? previous?.data(forKey: "recents") ?? earlier?.data(forKey: "recents"))
            .flatMap { try? JSONDecoder().decode([String: Date].self, from: $0) } ?? [:]
    }
    private static func canonical(_ url: URL) -> URL { url.resolvingSymlinksInPath().standardizedFileURL }
    private func id(for url: URL) -> Int {
        if let prior = stableIDs[url] { return prior }
        nextID += 1; stableIDs[url] = nextID; return nextID
    }
    private func readGame(_ input: URL) -> Item? {
        guard let game = Game.read(input) else { return nil }
        return Item(id: id(for: game.url), url: game.url, title: game.title, credits: game.credits, icon: game.icon)
    }
    func refresh() {
        var resolved: [URL: Item] = [:]
        for url in manual {
            if let game = readGame(url) { resolved[game.url] = game }
        }
        var places: [PreviewLocation] = []
        var membership: [Int: Set<URL>] = [:]
        for url in roots.sorted(by: { $0.path.localizedStandardCompare($1.path) == .orderedAscending }) {
            let i = id(for: url)
            let children = try? FileManager.default.contentsOfDirectory(
                at: url, includingPropertiesForKeys: [.isDirectoryKey], options: [.skipsHiddenFiles])
            places.append(PreviewLocation(id: i, url: url, online: children != nil))
            let current: [Item]
            if let children {
                current = children.filter { (try? $0.resourceValues(forKeys: [.isDirectoryKey]).isDirectory) == true }
                    .compactMap(readGame)
                snapshotAtRoot[url] = current
            } else { current = snapshotAtRoot[url] ?? [] }
            membership[i] = Set(current.map(\.url))
            for game in current where !ignored.contains(game.url) { resolved[game.url] = game }
        }
        visibleAtRoot = membership
        locations = places
        games = resolved.values.sorted {
            let l = recent[$0.url.path] ?? .distantPast, r = recent[$1.url.path] ?? .distantPast
            return l == r ? $0.title.localizedStandardCompare($1.title) == .orderedAscending : l > r
        }
        if !visibleGames.contains(where: { $0.id == selected }) { selected = visibleGames.first?.id ?? 0 }
    }
    var visibleGames: [Item] {
        if tab == 1 { return games.filter { recent[$0.url.path] != nil } }
        if tab >= 2 { return games.filter { visibleAtRoot[tab]?.contains($0.url) == true } }
        return games
    }
    func lastPlayed(_ game: Item) -> String {
        guard let date = recent[game.url.path] else { return ui("未游玩") }
        if Date().timeIntervalSince(date) < 60 { return ui("刚刚") }
        if Calendar.current.isDateInToday(date) { return ui("今天") }
        if Calendar.current.isDateInYesterday(date) { return ui("昨天") }
        let f = DateFormatter(); f.locale = Locale(identifier: ClientLanguage.code); f.setLocalizedDateFormatFromTemplate("MMMd")
        return f.string(from: date)
    }
    private func save() {
        defaults?.set(manual.map(\.path).sorted(), forKey: "manualGamePaths")
        defaults?.set(roots.map(\.path).sorted(), forKey: "libraryDirectories")
        defaults?.set(ignored.map(\.path).sorted(), forKey: "ignoredGamePaths")
        if let data = try? JSONEncoder().encode(recent) { defaults?.set(data, forKey: "recents") }
    }
    @discardableResult func addGame(_ url: URL) -> Bool {
        guard let game = readGame(url) else { return false }
        manual.insert(game.url); ignored.remove(game.url)
        tab = 0; query = ""; save(); refresh(); selected = game.id
        return true
    }
    @discardableResult func addDirectory(_ input: URL) -> Bool {
        let url = Self.canonical(input)
        guard FileManager.default.isReadableFile(atPath: url.path), Game.read(url) == nil,
              (try? url.resourceValues(forKeys: [.isDirectoryKey]).isDirectory) == true else { return false }
        roots.insert(url); tab = id(for: url); query = ""; save(); refresh()
        return true
    }
    func removeGame(_ game: Item) { manual.remove(game.url); ignored.insert(game.url); save(); refresh() }
    func removeLocation(_ place: PreviewLocation) {
        roots.remove(place.url); snapshotAtRoot[place.url] = nil
        if tab == place.id { tab = 0 }; save(); refresh()
    }
    private var activePanel: NSOpenPanel?
    func choose(_ type: ImportKind) {
        if let current = activePanel { current.makeKeyAndOrderFront(nil); return }
        // Start outside SwiftUI's view update; AppKit manages the nonblocking sheet lifecycle.
        DispatchQueue.main.async { [weak self] in self?.presentImportPanel(type) }
    }
    private func presentImportPanel(_ type: ImportKind) {
        guard activePanel == nil else { return }
        let panel = NSOpenPanel()
        panel.title = ui(type.rawValue)
        panel.prompt = ui("添加")
        panel.canChooseFiles = false; panel.canChooseDirectories = true; panel.allowsMultipleSelection = false
        panel.message = type == .game ? ui("选择游戏文件夹") : ui("选择存放游戏的目录")
        activePanel = panel
        let finish: (NSApplication.ModalResponse) -> Void = { [weak self, weak panel] result in
            guard let self, let panel else { return }
            self.activePanel = nil
            guard result == .OK, let input = panel.url else { return }
            #if CPYMO_DEMO
            self.message = ui("演示版只展示界面，不会写入游戏库。")
            return
            #endif
            if type == .game {
                if !self.addGame(input) { self.message = ui("请选择包含 gameconfig.txt 的单个游戏文件夹。要添加整个目录，请使用左侧「位置」的加号。") }
            } else if !self.addDirectory(input) {
                self.message = ui("请选择存放游戏的上一级目录，而不是单个游戏文件夹。")
            }
        }
        if let window, window.isVisible { panel.beginSheetModal(for: window, completionHandler: finish) }
        else { panel.begin(completionHandler: finish) }
    }
    func play(_ game: Item) {
        #if CPYMO_DEMO
        message = ui("这是界面演示版，不能启动游戏。")
        return
        #endif
        guard !isPlaying else { return }
        guard Game.read(game.url) != nil else { message = ui("游戏目录暂不可用。"); return }
        do {
            let session = try GameSession.prepare(game)
            let settings = NSWorkspace.OpenConfiguration()
            settings.environment = ["CPYMO_UI_LANGUAGE": ClientLanguage.code]
            if defaults?.bool(forKey: "gameSuperResolution2x") == true {
                settings.environment["CPYMO_SUPER_RESOLUTION"] = "auto"
            }
            settings.arguments = [game.url.path] + GameFonts.launchArguments(for: defaults?.string(forKey: GameFonts.preferenceKey))
            settings.activates = true; settings.createsNewApplicationInstance = true
            isPlaying = true
            NSWorkspace.shared.openApplication(at: session.app, configuration: settings) { [self] app, error in
                Task { @MainActor in
                    if let app {
                        self.running = app
                        self.recent[game.url.path] = Date(); self.save(); self.refresh()
                        if app.isTerminated { self.completeGame(); return }
                        self.runningObserver = app.observe(\.isTerminated, options: [.new]) { [weak self] _, change in
                            if change.newValue == true { Task { @MainActor in self?.completeGame() } }
                        }
                    } else {
                        self.completeGame()
                        self.message = String(format: ui("启动失败：%@"), error?.localizedDescription ?? ui("无法打开游戏"))
                    }
                }
            }
        } catch { message = String(format: ui("启动失败：%@"), error.localizedDescription) }
    }
    private func completeGame() {
        runningObserver = nil; running = nil; isPlaying = false
    }
    private var clientTestStarted = false
    func testClient(root: URL, out: String) {
        guard !clientTestStarted else { return }
        try? "started".write(toFile: out + ".started", atomically: true, encoding: .utf8)
        clientTestStarted = true
        func wrap(_ lines: [String], pass: Bool) {
            try? (lines.joined(separator: "\n") + "\n" + (pass ? "PASS" : "FAIL"))
                .write(toFile: out, atomically: true, encoding: .utf8)
            NSApp.terminate(nil)
        }
        let movie = root.appendingPathComponent("movie")
        let first = addGame(movie)
        let single = games.count == 1 && locations.isEmpty
        let rootsOK = addDirectory(root) && games.count == 15 && locations.count == 1
        let newDir = root.appendingPathComponent("discovered")
        try? FileManager.default.createDirectory(at: newDir, withIntermediateDirectories: true)
        try? "gametitle,新增样本".write(to: newDir.appendingPathComponent("gameconfig.txt"), atomically: true, encoding: .utf8)
        refresh()
        let rescan = games.count == 16
        tab = 0
        refresh()
        guard first, single, rootsOK, rescan,
              let fixture = games.first(where: { $0.url == Self.canonical(movie) }) else {
            wrap(["single=\(single) roots=\(rootsOK) rescan=\(rescan) total=\(games.count)"], pass: false); return
        }
        func scrollViews(_ v: NSView) -> [NSScrollView] {
            (v as? NSScrollView).map { [$0] } ?? v.subviews.flatMap(scrollViews)
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(500)) {
            let scrolls = self.window?.contentView.map(scrollViews) ?? []
            let overflow = scrolls.contains { $0.hasVerticalScroller && ($0.documentView?.bounds.height ?? 0) > $0.contentSize.height }
            let help = NSApp.mainMenu?.items.contains {
                $0.submenu?.item(withTitle: ui("关于 CPyMO")) != nil && $0 !== NSApp.mainMenu?.items.first
            } == true
            var lines = ["single, folder, dedup, detection: PASS", "scroll viewport overflow: \(overflow) (\(scrolls.count) scroll views)", "launcher About in Help: \(help)"]
            self.play(fixture)
            @MainActor func verify(_ count: Int) {
                if count > 35 {
                    if let app = self.running { _ = app.terminate() }
                    wrap(lines + ["launch timeout: \(self.message ?? "-")"], pass: false); return
                }
                if let app = self.running, !app.isTerminated,
                   let location = app.bundleURL, let gameBundle = Bundle(url: location) {
                    let name = app.localizedName ?? ""
                    let icon = gameBundle.url(forResource: "GameIcon", withExtension: "icns")
                    let iconOK = icon.flatMap(NSImage.init(contentsOf:)) != nil
                    let creditsOK = gameBundle.url(forResource: "About", withExtension: "txt") != nil
                    lines += ["running game: \(name); PID=\(app.processIdentifier)", "padded icon decodes: \(iconOK); shared About: \(creditsOK)"]
                    let nativeName = name == fixture.title
                    DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(650)) {
                        let alive = !app.isTerminated
                        _ = app.terminate()
                        wrap(lines + ["game remained running: \(alive)"], pass: overflow && help && nativeName && iconOK && creditsOK && alive)
                    }
                } else {
                    DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(150)) { verify(count + 1) }
                }
            }
            verify(0)
        }
    }
    @Published var tab = 0
    @Published var selected = 0
    @Published var query = ""
    @Published var glass = true
    @Published private(set) var appearance: PreviewAppearance = .system
    @Published private var systemScheme: ColorScheme = PreviewState.systemColorScheme()
    private var observation: NSKeyValueObservation?
    private weak var window: NSWindow?
    private var didVerifyWindow = false
    private var didVerifyPanel = false
    private var didVerifyReopen = false

    var effectiveScheme: ColorScheme { appearance.scheme ?? systemScheme }

    private static func scheme(for appearance: NSAppearance?) -> ColorScheme {
        appearance?.bestMatch(from: [.aqua, .darkAqua]) == .darkAqua ? .dark : .light
    }

    private static func systemColorScheme() -> ColorScheme {
        scheme(for: NSApp?.effectiveAppearance)
    }

    private func syncSystemAppearance() {
        let current = PreviewState.systemColorScheme()
        if systemScheme != current { systemScheme = current }
        if appearance == .system { refreshWindow() }
    }

    func attach(_ w: NSWindow) {
        if window === w { return }
        window = w
        observation = NSApp.observe(\.effectiveAppearance, options: [.new]) { [weak self] _, _ in
            Task { @MainActor in self?.syncSystemAppearance() }
        }
        syncSystemAppearance()
        applyWindowAppearance(appearance)
        let args = CommandLine.arguments
        if let i = args.firstIndex(of: "--test-client"), args.count > i + 2 {
            let root = URL(fileURLWithPath: args[i + 1]), out = args[i + 2]
            DispatchQueue.main.async { self.testClient(root: root, out: out) }
        }
        if let i = args.firstIndex(of: "--test-import-panels"), args.count > i+1, !didVerifyPanel {
            didVerifyPanel = true
            let out = args[i+1]
            DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(400)) {
                self.choose(.game)
                DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(500)) {
                    let game = self.activePanel
                    let single = game != nil && game === w.attachedSheet && game?.title == ui("添加游戏") && game?.message == ui("选择游戏文件夹")
                        && game?.canChooseDirectories == true && game?.allowsMultipleSelection == false
                    game?.cancel(nil)
                    DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(380)) {
                        self.choose(.location)
                        DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(500)) {
                            let location = self.activePanel
                            let folder = location != nil && location === w.attachedSheet && location?.title == ui("添加游戏目录") && location?.message == ui("选择存放游戏的目录")
                            location?.cancel(nil)
                            let credits = Bundle.main.url(forResource: "About", withExtension: "txt")
                                .flatMap { try? String(contentsOf: $0, encoding: .utf8) } ?? ""
                            let lines = credits.split(whereSeparator: \.isNewline).map(String.init)
                            let widths = lines.map { ($0 as NSString).size(withAttributes: [.font: NSFont.systemFont(ofSize: 12)]).width }
                            let fit = lines.count == 3 && widths.allSatisfy { $0 < 160 }
                            let msg = "game sheet=\(single); directory sheet=\(folder); credits widths=\(widths)\n" + (single && folder && fit ? "PASS" : "FAIL")
                            try? msg.write(toFile: out, atomically: true, encoding: .utf8)
                            NSApp.terminate(nil)
                        }
                    }
                }
            }
        }
        if !didVerifyReopen, let i = args.firstIndex(of: "--test-reopen"), args.count > i+1 {
            didVerifyReopen = true
            let out = args[i+1]
            DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(350)) {
                w.performClose(nil)
                DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(250)) {
                    try? "window closed=\(!w.isVisible); pid=\(ProcessInfo.processInfo.processIdentifier)"
                      .write(toFile: out+".closed", atomically: true, encoding: .utf8)
                    DispatchQueue.main.asyncAfter(deadline: .now() + .seconds(3)) {
                        let reopened = NSApp.windows.contains { $0.title == ui("游戏库") && $0.isVisible }
                        try? "reopened=\(reopened); pid=\(ProcessInfo.processInfo.processIdentifier)"
                          .write(toFile: out, atomically: true, encoding: .utf8)
                        NSApp.terminate(nil)
                    }
                }
            }
        }
        if !didVerifyWindow, let n = args.firstIndex(of: "--test-window-appearance"), args.indices.contains(n + 1) {
            didVerifyWindow = true
            let path = args[n + 1]
            DispatchQueue.main.async { self.verifyWindowAppearance(path: path) }
        }
    }

    func setAppearance(_ choice: PreviewAppearance) {
        if choice == .system { syncSystemAppearance() }
        appearance = choice
        defaults?.set(choice.defaultsValue, forKey: PreviewAppearance.defaultsKey)
        applyWindowAppearance(choice)
    }

    private func applyWindowAppearance(_ choice: PreviewAppearance) {
        switch choice {
        case .system: window?.appearance = nil
        case .light: window?.appearance = NSAppearance(named: .aqua)
        case .dark: window?.appearance = NSAppearance(named: .darkAqua)
        }
        refreshWindow()
    }

    private func refreshWindow() {
        window?.contentView?.needsDisplay = true
        window?.invalidateShadow()
    }

    private func verifyWindowAppearance(path: String) {
        guard let window else { return }
        // Simulate the two system appearances in this test process only.
        var lines: [String] = []
        var pass = true
        func inspect(_ label: String) -> [NSRect] {
            window.contentView?.superview?.layoutSubtreeIfNeeded()
            let frames = [NSWindow.ButtonType.closeButton, .miniaturizeButton, .zoomButton].compactMap { kind -> NSRect? in
                guard let button = window.standardWindowButton(kind), !button.isHidden else { return nil }
                return window.convertToScreen(button.convert(button.bounds, to: nil))
            }
            let centers = frames.map { window.frame.maxY - $0.midY }
            lines.append("\(label): native toolbar=\(window.toolbar != nil), style=\(window.toolbarStyle.rawValue) \(frames.map { "\($0.width)x\($0.height)" }) top-centers=\(centers)")
            pass = pass && window.toolbar != nil && frames.count == 3
                && centers.allSatisfy { $0 >= 20 }
            return frames
        }
        let initial = inspect("initial")
        lines.append("title=\(window.title) default-frame=\(window.frame.size)")
        if let items = window.toolbar?.visibleItems {
            for item in items {
                let box = item.view.flatMap { $0.window == window ? $0.convert($0.bounds, to: nil) : nil }
                lines.append("toolbar-item=\(item.itemIdentifier.rawValue) frame=\(String(describing: box))")
            }
        }

        let scenarios: [(NSAppearance.Name, PreviewAppearance)] = [(.darkAqua, .light), (.aqua, .dark)]
        func run(_ index: Int) {
            guard index < scenarios.count else {
                NSApp.appearance = nil
                try? (lines.joined(separator: "\n") + "\n" + (pass ? "PASS" : "FAIL"))
                    .write(toFile: path, atomically: true, encoding: .utf8)
                NSApp.terminate(nil)
                return
            }
            let (base, manual) = scenarios[index]
            NSApp.appearance = NSAppearance(named: base)
            // Let the simulated OS preference propagate before exercising the menu action.
            DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(150)) {
                self.setAppearance(manual)
                DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(150)) {
                    let forcedFrames = inspect("manual-\(manual.rawValue)")
                    let explicitOK = Self.scheme(for: window.effectiveAppearance) == manual.scheme
                        && self.effectiveScheme == manual.scheme
                    self.setAppearance(.system)
                    let expected: ColorScheme = base == .darkAqua ? .dark : .light
                    let followed = Self.scheme(for: window.effectiveAppearance) == expected
                        && self.effectiveScheme == expected
                    let restoredFrames = inspect("restored-\(base.rawValue)")
                    lines.append("system=\(base.rawValue) forced=\(explicitOK) restored-immediately=\(followed)")
                    pass = pass && explicitOK && followed
                        && forcedFrames.map(\.size) == initial.map(\.size)
                        && restoredFrames.map(\.size) == initial.map(\.size)
                    run(index + 1)
                }
            }
        }
        run(0)
    }
    @Published var showSidebar = true
    @Published var showDetails = true
    @Published var reversed = false
}

private struct WindowAppearanceLink: NSViewRepresentable {
    let state: PreviewState
    func makeNSView(context: Context) -> BridgeView {
        let v = BridgeView()
        v.state = state
        return v
    }
    func updateNSView(_ view: BridgeView, context: Context) { view.state = state }
    final class BridgeView: NSView {
        weak var state: PreviewState?
        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            if let window { state?.attach(window) }
        }
    }
}

private enum GameFonts {
    struct Face: Identifiable {
        let id: String
        let label: String
        let descriptor: CTFontDescriptor
    }
    static let preferenceKey = "gameFontSelection"
    static let defaultToken = "default"
    static let sampleName = "小雨"
    static let chinese = "翻开下一页，故事还在继续。"
    static let japanese = "ページをめくると、物語は続く。"
    static var localDirectory: URL {
        FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("CPyMO/Fonts", isDirectory: true)
    }
    static let fileExtensions = ["ttf", "otf", "ttc"]
    static func descriptors(at url: URL) -> [CTFontDescriptor] {
        CTFontManagerCreateFontDescriptorsFromURL(url as CFURL) as? [CTFontDescriptor] ?? []
    }
    static func postScriptName(_ descriptor: CTFontDescriptor) -> String? {
        CTFontDescriptorCopyAttribute(descriptor, kCTFontNameAttribute) as? String
    }
    static func systemFaces() -> [Face] {
        let names = CTFontManagerCopyAvailablePostScriptNames() as? [String] ?? []
        return Set(names).compactMap { name -> Face? in
            let f = CTFontCreateWithName(name as CFString, 14, nil)
            guard CTFontCopyPostScriptName(f) as String == name,
                  let path = CTFontCopyAttribute(f, kCTFontURLAttribute) as? URL,
                  path.isFileURL, FileManager.default.isReadableFile(atPath: path.path) else { return nil }
            return Face(id: "system:" + name, label: CTFontCopyDisplayName(f) as String,
                        descriptor: CTFontCopyFontDescriptor(f))
        }.sorted { $0.label.localizedStandardCompare($1.label) == .orderedAscending }
    }
    static func localFaces(in directory: URL = localDirectory) -> [Face] {
        let entries = (try? FileManager.default.contentsOfDirectory(at: directory,
                            includingPropertiesForKeys: [.isRegularFileKey], options: [.skipsHiddenFiles])) ?? []
        return entries.flatMap { url -> [Face] in
            let ext = url.pathExtension.lowercased()
            guard fileExtensions.contains(ext),
                  (try? url.resourceValues(forKeys: [.isRegularFileKey]).isRegularFile) == true else { return [] }
            let stored = url.deletingPathExtension().lastPathComponent
            let label = stored.split(separator: "-", maxSplits: 1).dropFirst().first.map(String.init) ?? stored
            let token = "local:" + url.lastPathComponent
            var seen = Set<String>()
            let list = descriptors(at: url)
            if ext != "ttc", let first = list.first, list.count == 1 {
                return [Face(id: token, label: label, descriptor: first)]
            }
            return list.compactMap { face in
                guard let ps = postScriptName(face), !ps.contains("|"), seen.insert(ps).inserted else { return nil }
                let name = CTFontDescriptorCopyAttribute(face, kCTFontDisplayNameAttribute) as? String ?? ps
                return Face(id: token + "|" + ps, label: label + " (" + name + ")", descriptor: face)
            }
        }.sorted { $0.label.localizedStandardCompare($1.label) == .orderedAscending }
    }
    static func importFont(_ input: URL, into directory: URL = localDirectory) throws -> String {
        let scoped = input.startAccessingSecurityScopedResource()
        defer { if scoped { input.stopAccessingSecurityScopedResource() } }
        let meta = try input.resourceValues(forKeys: [.isRegularFileKey, .fileSizeKey])
        let ext = input.pathExtension.lowercased()
        let limit = 128 * 1024 * 1024
        guard meta.isRegularFile == true, (meta.fileSize ?? .max) <= limit,
              fileExtensions.contains(ext) else {
            throw CocoaError(.fileReadCorruptFile, userInfo: [NSLocalizedDescriptionKey: ui("请选择可读的 TTF、OTF 或 TTC 字体文件（不超过 128 MB）。")])
        }
        let faces = descriptors(at: input)
        let data = try Data(contentsOf: input, options: .mappedIfSafe)
        let collection = data.starts(with: Array("ttcf".utf8))
        let standalone = data.starts(with: [0,1,0,0]) ||
            data.starts(with: Array("OTTO".utf8)) || data.starts(with: Array("true".utf8))
        guard data.count > 12, data.count <= limit, !faces.isEmpty,
              (ext == "ttc" ? collection : standalone && faces.count == 1) else {
            throw CocoaError(.fileReadCorruptFile, userInfo: [NSLocalizedDescriptionKey: ui("无法读取这个字体文件。")])
        }
        if collection && !faces.contains(where: { postScriptName($0).map { !$0.contains("|") } ?? false }) {
            throw CocoaError(.fileReadCorruptFile)
        }
        let hash = SHA256.hash(data: data).prefix(8).map { String(format: "%02x",$0) }.joined()
        let title = input.deletingPathExtension().lastPathComponent.replacingOccurrences(of: "|", with: "｜").replacingOccurrences(of: ":", with: "：")
        let short = String(String.UnicodeScalarView(title.unicodeScalars.prefix(40)))
        let name = hash + "-" + short + "." + ext
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true,
                                                attributes: [.posixPermissions: 0o700])
        let target = directory.appendingPathComponent(name)
        if (try? Data(contentsOf: target)) != data { try data.write(to: target, options: .atomic) }
        let token = "local:" + name
        if collection, let ps = faces.compactMap(postScriptName).first(where: { !$0.contains("|") }) {
            return token + "|" + ps
        }
        return token
    }
    static func launchArguments(for token: String?, in directory: URL = localDirectory) -> [String] {
        guard let token else { return [] }
        if token.hasPrefix("system:") {
            let name = String(token.dropFirst(7))
            return name.isEmpty ? [] : ["--cpymo-system-font",name]
        }
        guard token.hasPrefix("local:") else { return [] }
        let value = String(token.dropFirst(6))
        let split = value.split(separator: "|", maxSplits: 1)
        guard let entry = split.first else { return [] }
        let name = String(entry)
        guard !name.isEmpty, !name.hasPrefix("."), !name.contains("/"), !name.contains(":") else { return [] }
        let path = directory.appendingPathComponent(name).path
        guard FileManager.default.isReadableFile(atPath: path) else { return [] }
        if split.count == 2 { return ["--cpymo-local-font",path,String(split[1])] }
        return ["--cpymo-local-font",path]
    }
    static func coversSample(using font: CTFont) -> Bool {
        let chars = Array((sampleName + chinese + japanese).utf16)
        var glyphs = Array(repeating: CGGlyph(0), count: chars.count)
        return CTFontGetGlyphsForCharacters(font, chars, &glyphs, chars.count)
    }
}

@MainActor private final class GameFontUIState: ObservableObject {
    @Published var systemFaces: [GameFonts.Face] = []
    @Published var localFaces: [GameFonts.Face] = []
    @Published var importOpen = false
    @Published var importError: String?
    @Published var loaded = false
}

private enum InterfaceLanguage: String, CaseIterable {
    case system, simplified = "zh-Hans", traditional = "zh-Hant", english = "en", japanese = "ja"

    static let key = "interfaceLanguage"
    static let pageKey = "settingsPage"
    var label: String {
        switch self {
        case .system: ui("跟随系统")
        case .simplified: "简体中文"
        case .traditional: "繁體中文"
        case .english: "English"
        case .japanese: "日本語"
        }
    }

    static func following(_ languages: [String]) -> Self {
        for id in languages {
            let locale = Locale(identifier: id)
            switch locale.language.languageCode?.identifier {
            case "zh":
                if let script = locale.language.script?.identifier {
                    return script == "Hant" ? .traditional : .simplified
                }
                switch locale.region?.identifier {
                case "TW", "HK", "MO": return .traditional
                default: return .simplified
                }
            case "en": return .english
            case "ja": return .japanese
            default: continue
            }
        }
        return .simplified
    }
}

private enum ClientLanguage {
    static var code: String { code(using: .standard) }
    static func searchHelp(in language: String) -> String {
        let title = text("搜索游戏", in: language)
        return language == "en" ? title + " (⌘F)" : title + "（⌘F）"
    }
    static func code(using preferences: UserDefaults) -> String {
        resolved(preferences.string(forKey: InterfaceLanguage.key), Locale.preferredLanguages)
    }
    static func resolved(_ preference: String?, _ languages: [String]) -> String {
        if let preference, let selected = InterfaceLanguage(rawValue: preference), selected != .system {
            return selected.rawValue
        }
        return InterfaceLanguage.following(languages).rawValue
    }
    static func text(_ key: String, in language: String) -> String {
        tables[language]?[key] ?? key
    }
    static let tables: [String: [String: String]] = {
        guard let url = Bundle.main.url(forResource: "UILanguages", withExtension: "plist"),
              let data = try? Data(contentsOf: url),
              let translations = try? PropertyListDecoder().decode([String: [String: String]].self, from: data)
        else { return [:] }
        return translations
    }()
}

private func ui(_ key: String) -> String { ClientLanguage.text(key, in: ClientLanguage.code) }

private struct SettingsPageSwitch: View {
    @Binding var page: String
    @Environment(\.colorScheme) private var scheme
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @Environment(\.accessibilityReduceTransparency) private var reduceTransparency
    @StateObject private var motion = Motion()

    private final class Motion: ObservableObject {
        struct Visual {
            var trackedX: CGFloat?
            var settledPage: String?
            var settleID = 0
        }
        @Published var visual = Visual()

        func track(_ x: CGFloat) { visual.trackedX = x }
        func settle(on page: String) {
            visual = Visual(trackedX: nil, settledPage: page, settleID: visual.settleID + 1)
        }

        var wasDragged = false
        var horizontal: Bool?
    }

    private static let segment: CGFloat = 92
    private static let inset: CGFloat = 2
    private static let height: CGFloat = 32
    private static let space = "CPyMO.SettingsPageSwitch"
    private static let snap = Animation.spring(response: 0.29, dampingFraction: 1)
    static func position(at x: CGFloat) -> CGFloat {
        min(segment, max(0, x - inset - segment / 2))
    }
    static func isHorizontal(_ translation: CGSize) -> Bool {
        abs(translation.width) > abs(translation.height)
    }
    static func canCommit(at y: CGFloat) -> Bool {
        (-8...height + 8).contains(y)
    }
    static func destination(at x: CGFloat) -> String {
        x < inset + segment ? "general" : "font"
    }

    var body: some View {
        let dark = scheme == .dark
        let accent = dark ? Color(red: 0.46, green: 0.64, blue: 0.98) : Color(red: 0.20, green: 0.39, blue: 0.89)
        let resting = (motion.visual.settledPage ?? page) == "font" ? Self.segment : 0
        let width = Self.segment * 2 + Self.inset * 2
        let dragging = motion.visual.trackedX != nil
        let animation = reduceMotion ? nil : Self.snap
        ZStack(alignment: .leading) {
            Capsule().fill(.primary.opacity(dark ? 0.085 : 0.065))
            Capsule().strokeBorder(.primary.opacity(dark ? 0.12 : 0.07), lineWidth: 1)
            GlassEffectContainer(spacing: 0) {
                Capsule()
                    .fill(accent.opacity(reduceTransparency ? 0.22 : dragging ? 0.16 : 0.09))
                    .frame(width: Self.segment, height: Self.height - Self.inset * 2)
                    .glassEffect(reduceTransparency ? .identity : .regular.tint(accent.opacity(0.21)), in: .capsule)
                    .offset(x: Self.inset + (motion.visual.trackedX ?? resting))
                    .animation(animation, value: motion.visual.settleID)
                    .frame(width: width, height: Self.height, alignment: .leading)
            }
            .allowsHitTesting(false)
            .accessibilityHidden(true)
            HStack(spacing: 0) {
                segment(ui("通用"), "general")
                segment(ui("游戏字体"), "font")
            }
            .padding(.horizontal, Self.inset)
        }
        .frame(width: width, height: Self.height)
        .contentShape(Capsule())
        .coordinateSpace(name: Self.space)
        .simultaneousGesture(
            DragGesture(minimumDistance: 4, coordinateSpace: .named(Self.space))
                .onChanged {
                    motion.wasDragged = true
                    if motion.horizontal == nil {
                        motion.horizontal = Self.isHorizontal($0.translation)
                    }
                    if motion.horizontal == true {
                        motion.track(Self.position(at: $0.location.x))
                    }
                }
                .onEnded { gesture in
                    let commits = motion.horizontal == true && Self.canCommit(at: gesture.location.y)
                    if motion.visual.trackedX != nil {
                        settle(on: commits ? Self.destination(at: gesture.location.x) : page)
                    }
                    motion.horizontal = nil
                    DispatchQueue.main.async { motion.wasDragged = false }
                }
        )
        .accessibilityElement(children: .contain)
        .accessibilityLabel(ui("设置页面"))
    }

    private func settle(on value: String) {
        motion.settle(on: value)
        if page != value { page = value }
    }

    static func verifyMotion() {
        let m = Motion()
        m.track(20); m.track(92)
        precondition(m.visual.trackedX == 92 && m.visual.settleID == 0)
        m.settle(on: "general")
        precondition(m.visual.trackedX == nil && m.visual.settledPage == "general" && m.visual.settleID == 1)
        m.settle(on: "font")
        precondition(m.visual.trackedX == nil && m.visual.settledPage == "font" && m.visual.settleID == 2)
    }

    private func segment(_ label: String, _ value: String) -> some View {
        let selected = page == value || (page != "font" && value == "general")
        return Button {
            if !motion.wasDragged && !selected { settle(on: value) }
        } label: {
            Text(label)
                .font(.system(size: 13, weight: selected ? .semibold : .medium))
                .foregroundStyle(selected ? .primary : .secondary)
                .frame(width: Self.segment, height: Self.height)
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityAddTraits(selected ? .isSelected : [])
    }
}

private struct ClientSettingsView: View {
    @AppStorage(InterfaceLanguage.pageKey) private var page = "general"
    @Binding var language: String

    var body: some View {
        VStack(spacing: 0) {
            SettingsPageSwitch(page: $page)
            .padding(.top, 16)
            .padding(.bottom, 13)

            Divider()
            if page == "font" {
                GameFontSettingsView()
            } else {
                general
            }
        }
        .frame(width: 486)
    }

    @AppStorage("gameSuperResolution2x") private var superResolution = false

    private var general: some View {
        VStack(alignment: .leading, spacing: 16) {
            Text(ui("通用")).font(.title2.weight(.semibold))
            VStack(alignment: .leading, spacing: 8) {
                HStack(spacing: 12) {
                    Text(ui("界面语言"))
                        .font(.body.weight(.medium))
                        .accessibilityHidden(true)
                    Spacer(minLength: 12)
                    Picker(ui("界面语言"), selection: $language) {
                        ForEach(InterfaceLanguage.allCases, id: \.rawValue) {
                            Text($0.label).tag($0.rawValue)
                        }
                    }
                    .pickerStyle(.menu)
                    .labelsHidden()
                    .fixedSize(horizontal: true, vertical: false)
                    .frame(minWidth: 118, alignment: .trailing)
                }
                .frame(maxWidth: .infinity, alignment: .trailing)
                Text(ui("已打开的游戏需重新启动，游戏对白和字体不变"))
                    .font(.caption).foregroundStyle(.secondary)
            }
            Divider()
            VStack(alignment: .leading, spacing: 8) {
                Toggle(ui("自动超分辨率"), isOn: $superResolution)
                    .toggleStyle(.switch)
                Text(ui("随窗口大小增强画面，下次启动游戏时生效"))
                    .font(.caption).foregroundStyle(.secondary)
            }
        }
        .padding(22)
        .frame(width: 486, alignment: .leading)
    }
}


private struct GameFontSettingsView: View {
    @Environment(\.colorScheme) private var scheme
    @StateObject private var model = GameFontUIState()
    @AppStorage(GameFonts.preferenceKey) private var selection = GameFonts.defaultToken
    private var dark: Bool { scheme == .dark }
    private var dialogueInk: NSColor {
        dark ? .white : NSColor(srgbRed: 0.13, green: 0.19, blue: 0.26, alpha: 1)
    }
    private var nameFill: Color {
        dark ? Color(red: 0.23, green: 0.27, blue: 0.35) : Color(red: 0.78, green: 0.84, blue: 0.90)
    }
    private var dialogueFill: Color {
        dark ? Color(red: 0.15, green: 0.19, blue: 0.25) : Color(red: 0.945, green: 0.96, blue: 0.978)
    }
    private var outline: Color { (dark ? Color.white : Color.black).opacity(0.16) }
    private var backdrop: [Color] {
        if dark {
            return [Color(red: 0.24, green: 0.29, blue: 0.35), Color(red: 0.13, green: 0.17, blue: 0.22)]
        }
        return [Color(red: 0.90, green: 0.93, blue: 0.96), Color(red: 0.81, green: 0.86, blue: 0.92)]
    }
    private var previewName: some View {
        let ctFont = fontAt(14)
        let attributes: [NSAttributedString.Key: Any] = [
            kCTFontAttributeName as NSAttributedString.Key: ctFont,
            kCTForegroundColorAttributeName as NSAttributedString.Key: dialogueInk.cgColor
        ]
        let line = CTLineCreateWithAttributedString(NSAttributedString(string: GameFonts.sampleName, attributes: attributes))
        let box = CTLineGetBoundsWithOptions(line, .useGlyphPathBounds)
        return Canvas { context, size in
            context.withCGContext { cg in
                cg.saveGState()
                cg.translateBy(x: 0, y: size.height)
                cg.scaleBy(x: 1, y: -1)
                cg.textMatrix = .identity
                cg.textPosition = CGPoint(x: size.width / 2 - box.midX, y: size.height / 2 - box.midY)
                CTLineDraw(line, cg)
                cg.restoreGState()
            }
        }.accessibilityLabel(GameFonts.sampleName)
    }
    private var selectedFace: GameFonts.Face? {
        (model.localFaces + model.systemFaces).first { $0.id == selection }
    }
    private func fontAt(_ size: Double) -> CTFont {
        if let face = selectedFace {
            return CTFontCreateWithFontDescriptor(face.descriptor, size, nil)
        }
        return CTFontCreateWithName("PingFangSC-Regular" as CFString, size, nil)
    }
    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            Text(ui("游戏字体")).font(.title2.weight(.semibold))
            HStack(spacing: 10) {
                Picker(ui("字体"), selection: $selection) {
                    Text(ui("默认（苹方简体 常规）")).tag(GameFonts.defaultToken)
                    if !model.localFaces.isEmpty {
                        Section(ui("已导入字体")) {
                            ForEach(model.localFaces) { Text($0.label).tag($0.id) }
                        }
                    }
                    if !model.systemFaces.isEmpty {
                        Section(ui("系统字体")) {
                            ForEach(model.systemFaces) { Text($0.label).tag($0.id) }
                        }
                    }
                }.pickerStyle(.menu)
                 .frame(width: 272, alignment: .leading)
                Spacer(minLength: 8)
                Button(ui("添加字体…"), systemImage: "plus") { model.importOpen = true }
            }
            VStack(alignment: .leading, spacing: 9) {
                Text(ui("字体预览")).font(.callout.weight(.semibold))
                VStack(alignment: .leading, spacing: 5) {
                    previewName
                        .frame(width: 73, height: 25)
                        .background(nameFill, in: RoundedRectangle(cornerRadius: 6))
                        .overlay(RoundedRectangle(cornerRadius: 6).strokeBorder(outline,lineWidth: 1))
                    VStack(alignment: .leading, spacing: 6) {
                        Text(GameFonts.chinese).font(Font(fontAt(19)))
                        Text(GameFonts.japanese).font(Font(fontAt(17)))
                    }.frame(maxWidth: .infinity, alignment: .leading)
                     .padding(.horizontal, 13).padding(.top, 11).padding(.bottom, 16)
                     .background(dialogueFill,in: RoundedRectangle(cornerRadius: 7))
                     .overlay(alignment: .bottomTrailing) {
                         Image(systemName: "triangle.fill").font(.system(size: 6))
                             .rotationEffect(.degrees(180)).opacity(0.6).padding(8)
                             .accessibilityHidden(true)
                     }
                     .overlay(RoundedRectangle(cornerRadius: 7).strokeBorder(outline,lineWidth: 1))
                }.foregroundStyle(Color(nsColor: dialogueInk)).padding(11)
                 .background(LinearGradient(colors: backdrop,
                                            startPoint: .topLeading, endPoint: .bottomTrailing),
                             in: RoundedRectangle(cornerRadius: 10))
                if selectedFace != nil && !GameFonts.coversSample(using: fontAt(17)) {
                    Label(ui("这款字体缺少部分示例字，游戏中可能无法显示"), systemImage: "exclamationmark.triangle")
                        .font(.caption).foregroundStyle(.orange)
                }
            }
            Text(ui("下次启动游戏时生效")).font(.caption).foregroundStyle(.secondary)
        }.padding(22).frame(width: 486)
         .task {
             if !model.loaded {
                 model.localFaces = GameFonts.localFaces()
                 model.systemFaces = GameFonts.systemFaces()
                 if selection != GameFonts.defaultToken && selectedFace == nil { selection = GameFonts.defaultToken }
                 model.loaded = true
             }
         }
         .fileImporter(isPresented: $model.importOpen,
             allowedContentTypes: GameFonts.fileExtensions.compactMap { UTType(filenameExtension: $0) }) { result in
             do {
                 let token = try GameFonts.importFont(result.get())
                 model.localFaces = GameFonts.localFaces()
                 if model.localFaces.contains(where: { $0.id == token }) { selection = token }
             } catch { model.importError = error.localizedDescription }
         }
         .alert(ui("无法添加字体"), isPresented: Binding(get: { model.importError != nil }, set: { if !$0 { model.importError = nil } })) {
             Button(ui("确定"),role: .cancel) { model.importError = nil }
         } message: { Text(model.importError ?? "") }
    }
}

@main struct PreviewApp: App {
    @AppStorage(InterfaceLanguage.key) private var languagePreference = InterfaceLanguage.system.rawValue
    private var activeLanguage: String { ClientLanguage.resolved(languagePreference, Locale.preferredLanguages) }
    private let delegate = MenuDelegate()
    #if CPYMO_DEMO
    @StateObject private var state = PreviewState(defaults: nil)
    #else
    @StateObject private var state = PreviewState(defaults: (CommandLine.arguments.contains("--test-client") || CommandLine.arguments.contains("--test-reopen") || CommandLine.arguments.contains("--test-import-panels")) ? nil : .standard)
    #endif
    init() {
        let args = CommandLine.arguments
        if let i = args.firstIndex(of: "--test-appearance-preference"), args.count > i + 1 {
            guard let defaults = UserDefaults(suiteName: args[i+1]) else { exit(1) }
            let probe = PreviewState(defaults: defaults)
            if args.count > i + 2 {
                probe.setAppearance(PreviewAppearance.fromDefaults(args[i+2]))
            }
            print(probe.appearance.defaultsValue)
            exit(0)
        }
        if let i = args.firstIndex(of: "--test-font-import"), args.count > i + 2 {
            do {
                let root = URL(fileURLWithPath: args[i + 1], isDirectory: true)
                let sample = URL(fileURLWithPath: args[i + 2])
                let token = try GameFonts.importFont(sample, into: root)
                let items = GameFonts.localFaces(in: root)
                let launch = GameFonts.launchArguments(for: token, in: root)
                precondition(items.contains { $0.id == token })
                precondition(launch.count >= 2 && launch[0] == "--cpymo-local-font")
                print(launch[1])
                for item in items {
                    let args = GameFonts.launchArguments(for: item.id, in: root)
                    if args.count == 3 { print(args[2]) }
                }
                exit(0)
            } catch { fputs("Font import: \(error)\n",stderr); exit(1) }
        }
        if let i = args.firstIndex(of: "--test-runner-cache"), args.count > i + 3 {
            do {
                let root = URL(fileURLWithPath: args[i + 1], isDirectory: true)
                let g = URL(fileURLWithPath: args[i + 2], isDirectory: true)
                let game = Item(id: 3, url: g, title: args[i + 3], credits: [], icon: nil)
                let first = try GameSession.prepare(game, under: root)
                let stamp = first.app.appendingPathComponent("Contents/MacOS/CPyMO")
                let attrs = try FileManager.default.attributesOfItem(atPath: stamp.path)
                print(first.app.path)
                print(Bundle(url: first.app)?.bundleIdentifier ?? "nil")
                print(attrs[.systemFileNumber] ?? "nil")
                exit(0)
            } catch { fputs("Runner cache: \(error)\n", stderr); exit(1) }
        }
        if CommandLine.arguments.contains("--test-grid") {
            let ids = Array(0..<16)
            precondition(LibraryDisplaySwitch.position(at: -20) == 0)
            precondition(LibraryDisplaySwitch.position(at: 100) == 33)
            precondition(LibraryDisplaySwitch.destination(at: 16) == .list)
            precondition(LibraryDisplaySwitch.destination(at: 51) == .icons)
            precondition(TileLayout.columns(for: 560) == 4)
            precondition(TileLayout.columns(for: 400) == 3)
            precondition(TileLayout.columns(for: 653) == 5)
            precondition(TileLayout.fittedGap(for: 653, columns: 5) == 23.75)
            precondition(TileLayout.fittedGap(for: 140, columns: 1) == TileLayout.gap)
            precondition(TileLayout.move(ids, from: 1, direction: .down, columns: 4, mode: .icons) == 5)
            precondition(TileLayout.move(ids, from: 5, direction: .up, columns: 4, mode: .icons) == 1)
            precondition(TileLayout.move(ids, from: 5, direction: .left, columns: 4, mode: .icons) == 4)
            precondition(TileLayout.move(ids, from: 5, direction: .right, columns: 4, mode: .icons) == 6)
            precondition(TileLayout.move(ids, from: 15, direction: .down, columns: 4, mode: .icons) == 15)
            let key = "local.cpymo.qa." + UUID().uuidString
            if let test = UserDefaults(suiteName: key) {
                let a = PreviewState(defaults: test)
                precondition(a.libraryMode == .list)
                a.selected = 3
                a.setLibraryMode(.icons)
                precondition(a.selected == 3 && PreviewState(defaults: test).libraryMode == .icons)
                test.removePersistentDomain(forName: key)
            }
            print("PASS: adaptive grid, four directions, retained selection, list default and saved preference")
            exit(0)
        }
        if CommandLine.arguments.contains("--verify-interface-language") {
            print(ClientLanguage.code + "|" + ui("游戏库") + "|" + ui("界面语言"))
            exit(0)
        }
        if CommandLine.arguments.contains("--test-interface-language") {
            precondition(!SettingsPageSwitch.isHorizontal(CGSize(width: 3, height: 20)))
            precondition(SettingsPageSwitch.isHorizontal(CGSize(width: -20, height: 3)))
            precondition(!SettingsPageSwitch.canCommit(at: 70))
            precondition(SettingsPageSwitch.canCommit(at: 16))
            precondition(ClientLanguage.resolved("ja", ["en-US"]) == "ja")
            precondition(ClientLanguage.resolved("system", ["fr-FR", "zh-Hant-HK"]) == "zh-Hant")
            precondition(ClientLanguage.resolved(nil, ["fr-FR", "en-US"]) == "en")
            precondition(ClientLanguage.resolved("system", ["fr-FR"]) == "zh-Hans")
            precondition(ClientLanguage.tables.count == 3)
            for (code, table) in ClientLanguage.tables {
                precondition(table.count >= 110 && table["游戏库"] != nil, code)
            }
            precondition(MenuDelegate.localizedMenuTitle("Settings…", key: ",", command: true, action: nil, language: "ja") == "設定…")
            precondition(MenuDelegate.localizedMenuTitle("コピー", key: "c", command: true, action: "copy:", language: "zh-Hans") == "复制")
            precondition(MenuDelegate.localizedMenuTitle("Center", key: "", command: false, action: nil, language: "ja") == "中央に配置")
            precondition(ClientLanguage.text("最近游玩", in: "ja") == "最近プレイ")
            precondition(ClientLanguage.searchHelp(in: "zh-Hans") == "搜索游戏（⌘F）")
            precondition(ClientLanguage.searchHelp(in: "en") == "Search Games (⌘F)")
            precondition(MenuDelegate.isUnusedEditSubmenu("Spelling and Grammar", inEditMenu: true, hasSubmenu: true))
            precondition(!MenuDelegate.isUnusedEditSubmenu("Speech", inEditMenu: false, hasSubmenu: true))
            precondition(!MenuDelegate.isUnusedEditSubmenu("Copy", inEditMenu: true, hasSubmenu: false))
            precondition(MenuDelegate.localizedMenuTitle("置中", key: "", command: false, action: nil, language: "en") == "Center")
            SettingsPageSwitch.verifyMotion()
            precondition(SettingsPageSwitch.position(at: -1) == 0)
            precondition(SettingsPageSwitch.position(at: 94) == 46)
            precondition(SettingsPageSwitch.position(at: 200) == 92)
            precondition(SettingsPageSwitch.destination(at: 93) == "general")
            precondition(SettingsPageSwitch.destination(at: 94) == "font")
            precondition(InterfaceLanguage.allCases.count == 5)
            precondition(InterfaceLanguage.following(["ja-JP"]) == .japanese)
            precondition(InterfaceLanguage.following(["fr-FR", "en-US"]) == .english)
            precondition(InterfaceLanguage.following(["zh-Hant-TW"]) == .traditional)
            precondition(InterfaceLanguage.following(["zh-HK"]) == .traditional)
            precondition(InterfaceLanguage.following(["zh-Hans-CN"]) == .simplified)
            precondition(InterfaceLanguage.following(["fr-FR"]) == .simplified)
            let key = "local.cpymo.qa." + UUID().uuidString
            guard let prefs = UserDefaults(suiteName: key) else { fatalError("missing prefs") }
            prefs.set(InterfaceLanguage.japanese.rawValue, forKey: InterfaceLanguage.key)
            prefs.set("font", forKey: InterfaceLanguage.pageKey)
            precondition(ClientLanguage.code(using: prefs) == "ja")
            prefs.set(InterfaceLanguage.english.rawValue, forKey: InterfaceLanguage.key)
            precondition(ClientLanguage.code(using: prefs) == "en")
            prefs.set(InterfaceLanguage.traditional.rawValue, forKey: InterfaceLanguage.key)
            precondition(ClientLanguage.code(using: prefs) == "zh-Hant")
            prefs.set(InterfaceLanguage.japanese.rawValue, forKey: InterfaceLanguage.key)
            let reopened = UserDefaults(suiteName: key)
            precondition(reopened?.string(forKey: InterfaceLanguage.key) == "ja")
            precondition(reopened?.string(forKey: InterfaceLanguage.pageKey) == "font")
            prefs.removePersistentDomain(forName: key)
            print("PASS: languages, system fallback and settings preferences")
            exit(0)
        }
        if CommandLine.arguments.contains("--test-selection") {
            let ids = [0, 2, 4]
            precondition(adjacentID(ids, selected: 0, down: true) == 2)
            precondition(adjacentID(ids, selected: 4, down: false) == 2)
            precondition(adjacentID(ids, selected: 4, down: true) == 4)
            precondition(adjacentID(ids, selected: 0, down: false) == 0)
            precondition(adjacentID([], selected: 0, down: true) == nil)
            print("PASS: selection follows visible rows; boundaries are stable")
            exit(0)
        }
    }
    var body: some Scene {
        WindowGroup(ui("游戏库"), id: "library") {
            OriginalPreview(state: state, delegate: delegate)
                .id(activeLanguage)
                .frame(minWidth: 960, minHeight: 540)
                .onAppear { delegate.localizeMenus(for: activeLanguage) }
                .onChange(of: activeLanguage) { _, language in delegate.localizeMenus(for: language) }
                .onReceive(NotificationCenter.default.publisher(for: NSMenu.didBeginTrackingNotification)) { _ in
                    delegate.refreshMenuTitles()
                }
        }.defaultSize(width: 1152, height: 648).defaultLaunchBehavior(.presented)
        .commands {
            CommandGroup(replacing: .appInfo) {}
            CommandGroup(replacing: .help) {
                Button(ui("关于 CPyMO")) { delegate.about() }
            }
            CommandGroup(after: .toolbar) {
                Button(ui("搜索游戏")) {
                    NotificationCenter.default.post(name: .searchGames, object: nil)
                }.keyboardShortcut("f", modifiers: .command)
            }
            CommandGroup(replacing: .newItem) {
                Button(ui("添加游戏…")) { state.choose(.game) }.keyboardShortcut("o", modifiers: .command)
                Button(ui("添加游戏目录…")) { state.choose(.location) }.keyboardShortcut("o", modifiers: [.command, .shift])
            }
        }
        Settings {
            ClientSettingsView(language: $languagePreference)
                .id(activeLanguage)
                .environment(\.locale, Locale(identifier: activeLanguage))
                .environment(\.colorScheme, state.effectiveScheme)
                .preferredColorScheme(state.effectiveScheme)
                .onAppear { delegate.localizeMenus(for: activeLanguage) }
                .onChange(of: activeLanguage) { _, language in delegate.localizeMenus(for: language) }
        }
    }
}

@MainActor private struct GameSession {
    let app: URL

    private static func digest(_ bytes: Data) -> String {
        SHA256.hash(data: bytes).map { String(format: "%02x", $0) }.joined()
    }
    private static func codesign(_ args: [String]) throws -> Bool {
        let task = Process()
        task.executableURL = URL(fileURLWithPath: "/usr/bin/codesign")
        task.arguments = args
        task.standardOutput = FileHandle.nullDevice
        task.standardError = FileHandle.nullDevice
        try task.run(); task.waitUntilExit()
        return task.terminationStatus == 0
    }
    static func prepare(_ game: Item) throws -> Self {
        let fm = FileManager.default
        let parent = fm.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
            .appendingPathComponent("CPyMO/Game Runners", isDirectory: true)
        return try prepare(game, under: parent)
    }
    static func prepare(_ game: Item, under parent: URL) throws -> Self {
        let fm = FileManager.default
        let path = game.url.resolvingSymlinksInPath().standardizedFileURL.path
        let gameKey = digest(Data(path.utf8))
        let identity = "local.cpymo.macos.game." + gameKey
        let folder = parent.appendingPathComponent(gameKey, isDirectory: true)
        // Keep the durable identity in the parent path and make the bundle's own name
        // match the game too, for macOS surfaces that fall back to the .app filename.
        let sanitized = game.title.replacingOccurrences(of: "/", with: "／")
            .replacingOccurrences(of: ":", with: "：")
            .replacingOccurrences(of: "\u{0}", with: "")
            .trimmingCharacters(in: .whitespacesAndNewlines)
        let stem = sanitized.isEmpty || sanitized.hasPrefix(".")
            ? "游戏" : String(sanitized.prefix(55))
        let filename = stem + ".app"
        let readyApp = folder.appendingPathComponent(filename, isDirectory: true)
        let oldApp = folder.appendingPathComponent("Runner.app", isDirectory: true)
        let stamp = folder.appendingPathComponent("inputs.sha256")
        let nameStamp = folder.appendingPathComponent("runner-name.txt")
        let bundle = Bundle.main
        guard let executable = bundle.url(forResource: "CPyMO", withExtension: nil),
              let defaultIcon = bundle.url(forResource: "CPyMO", withExtension: "icns"),
              let credits = bundle.url(forResource: "About", withExtension: "txt") else {
            throw CocoaError(.fileNoSuchFile)
        }
        let iconBytes = game.icon.flatMap { try? Data(contentsOf: $0) }
        let gameIcon = iconBytes.flatMap(NSImage.init(data:)).flatMap(tileIcon)
        let defaultIconBytes = try Data(contentsOf: defaultIcon)
        let creditBytes = try Data(contentsOf: credits)
        guard let languageFile = bundle.url(forResource: "UILanguages", withExtension: "plist") else {
            throw CocoaError(.fileNoSuchFile)
        }
        let languageBytes = try Data(contentsOf: languageFile)
        let props: [String: Any] = [
            "CFBundleIdentifier": identity,
            "CFBundleName": game.title, "CFBundleDisplayName": game.title,
            "CFBundleDevelopmentRegion": "zh_CN", "CFBundleLocalizations": ["zh-Hans", "zh-Hant", "en", "ja"],
            "CFBundleExecutable": "CPyMO", "CFBundlePackageType": "APPL",
            "CFBundleIconFile": gameIcon == nil ? "CPyMO.icns" : "GameIcon.icns",
            "LSMinimumSystemVersion": "27.0", "NSHighResolutionCapable": true,
            "CFBundleShortVersionString": "0.4.19", "CFBundleVersion": "33"
        ]
        let plist = try PropertyListSerialization.data(fromPropertyList: props, format: .xml, options: 0)
        let inputs = [
            digest(try Data(contentsOf: executable, options: .mappedIfSafe)),
            digest(defaultIconBytes), digest(creditBytes), digest(languageBytes), digest(plist),
            iconBytes.map(digest) ?? "-"
        ].joined(separator: "\n")
        // Reuse the signed app byte-for-byte. The system, not CPyMO, remembers any consent.
        if (try? String(contentsOf: stamp, encoding: .utf8)) == inputs,
           try codesign(["--verify", "--strict", "-R=identifier \"\(identity)\"", readyApp.path]) {
            return Self(app: readyApp)
        }
        try fm.createDirectory(at: folder, withIntermediateDirectories: true,
                               attributes: [.posixPermissions: 0o700])
        let staging = folder.appendingPathComponent(".stage-" + UUID().uuidString, isDirectory: true)
        defer { try? fm.removeItem(at: staging) }
        let app = staging.appendingPathComponent(filename, isDirectory: true)
        let contents = app.appendingPathComponent("Contents", isDirectory: true)
        let macos = contents.appendingPathComponent("MacOS", isDirectory: true)
        let resources = contents.appendingPathComponent("Resources", isDirectory: true)
        try fm.createDirectory(at: macos, withIntermediateDirectories: true)
        try fm.createDirectory(at: resources, withIntermediateDirectories: true)
        try fm.copyItem(at: executable, to: macos.appendingPathComponent("CPyMO"))
        try defaultIconBytes.write(to: resources.appendingPathComponent("CPyMO.icns"), options: .atomic)
        try creditBytes.write(to: resources.appendingPathComponent("About.txt"), options: .atomic)
        try languageBytes.write(to: resources.appendingPathComponent("UILanguages.plist"), options: .atomic)
        try gameIcon?.write(to: resources.appendingPathComponent("GameIcon.icns"), options: .atomic)
        try plist.write(to: contents.appendingPathComponent("Info.plist"), options: .atomic)
        guard try codesign(["--force", "--sign", "-", app.path]),
              try codesign(["--verify", "--strict", "-R=identifier \"\(identity)\"", app.path]) else {
            throw NSError(domain: "CPyMO", code: 1, userInfo: [NSLocalizedDescriptionKey: ui("无法为游戏窗口准备签名。")])
        }
        if fm.fileExists(atPath: readyApp.path) {
            _ = try fm.replaceItemAt(readyApp, withItemAt: app, backupItemName: nil, options: [.usingNewMetadataOnly])
        } else {
            try fm.moveItem(at: app, to: readyApp)
        }
        // Remove only another verified copy of this exact game runner in our own directory.
        let oldName = (try? String(contentsOf: nameStamp, encoding: .utf8)) ?? oldApp.lastPathComponent
        if oldName != filename && oldName.hasSuffix(".app") && !oldName.hasPrefix(".")
            && !oldName.contains("/") && !oldName.contains(":") {
            let candidate = folder.appendingPathComponent(oldName, isDirectory: true)
            if fm.fileExists(atPath: candidate.path),
               (try? codesign(["--verify", "--strict", "-R=identifier \"\(identity)\"", candidate.path])) == true {
                try? fm.removeItem(at: candidate)
            }
        }
        try filename.write(to: nameStamp, atomically: true, encoding: .utf8)
        try inputs.write(to: stamp, atomically: true, encoding: .utf8)
        return Self(app: readyApp)
    }

    private static func tileIcon(_ source: NSImage) -> Data? {
        let n = 256
        guard source.size.width > 0, source.size.height > 0,
              let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: n, pixelsHigh: n, bitsPerSample: 8,
                    samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0),
              let context = NSGraphicsContext(bitmapImageRep: rep) else { return nil }
        NSGraphicsContext.saveGraphicsState()
        NSGraphicsContext.current = context
        context.imageInterpolation = NSImageInterpolation.none
        context.cgContext.clear(CGRect(x: 0, y: 0, width: n, height: n))
        let k = 202.0 / max(source.size.width, source.size.height)
        let w = source.size.width * k, h = source.size.height * k
        source.draw(in: CGRect(x: (Double(n) - w)/2, y: (Double(n) - h)/2, width: w, height: h))
        NSGraphicsContext.restoreGraphicsState()
        guard let png = rep.representation(using: .png, properties: [:]) else { return nil }
        func size(_ value: Int) -> Data {
            var n = UInt32(value).bigEndian
            return withUnsafeBytes(of: &n) { Data($0) }
        }
        return Data("icns".utf8) + size(16 + png.count) + Data("ic08".utf8) + size(8 + png.count) + png
    }
}

private enum SelectionFrames: PreferenceKey {
    static var defaultValue: [Int: Anchor<CGRect>] { [:] }
    static func reduce(value: inout [Int: Anchor<CGRect>], nextValue: () -> [Int: Anchor<CGRect>]) {
        value.merge(nextValue(), uniquingKeysWith: { _, new in new })
    }
}

private struct HighlightTravel: ViewModifier, Animatable {
    var x: CGFloat
    var y: CGFloat
    var animatableData: AnimatablePair<CGFloat, CGFloat> {
        get { AnimatablePair(x, y) }
        set { x = newValue.first; y = newValue.second }
    }
    func body(content: Content) -> some View { content.position(x: x, y: y) }
}
