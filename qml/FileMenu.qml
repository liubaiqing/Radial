import QtQuick
import QtQml.Models
import QtQuick.Dialogs

TraceMenu {
    id: project
    readonly property bool nativeDialogOpen: openDialog.visible || saveDialog.visible
    objectName: "projectMenu"
    width: 272

    required property QtObject backend
    required property QtObject settings
    required property var shortcutLabel
    readonly property bool confirming: changePrompt.visible || migration.visible
    readonly property var recentEntries: {
        let urls = [];
        try {
            const stored = JSON.parse(settings.recentProjects);
            if (Array.isArray(stored)) urls = stored;
        } catch (error) {
            return [];
        }
        return urls.filter(url => typeof url === "string").slice(0, 8)
                   .map(url => backend.projectFileInfo(url)).filter(info => info.url);
    }
    readonly property var exampleEntries: Array.from(backend.examples(), name => ({name: name}))
    property string projectStatus: ""
    signal settingsRequested()
    signal exportRequested()

    function openUnder(anchor) {
        const point = anchor.mapToItem(parent, 0, anchor.height + 8);
        popup(parent, point);
    }

    function remember(url) {
        const file = backend.projectFileInfo(url);
        if (!file.exists) return;
        const canonical = file.url.toString();
        settings.recentProjects = JSON.stringify(
            [canonical, ...recentEntries.map(info => info.url.toString()).filter(url => url !== canonical)].slice(0, 8)
        );
    }

    function forget(url) {
        const file = backend.projectFileInfo(url);
        if (!file.url) return;
        const canonical = file.url.toString();
        settings.recentProjects = JSON.stringify(
            recentEntries.map(info => info.url.toString()).filter(entry => entry !== canonical)
        );
    }

    required property var guardPaths
    function requestChange(action) {
        guardPaths(() => changeAfterPaths(action))
    }
    function changeAfterPaths(action) {
        if (backend.dirty()) {
            changePrompt.pending = action;
            changePrompt.open();
        } else {
            action();
        }
    }

    function create() {
        requestChange(() => backend.newDocument());
    }

    function chooseProjectFile() {
        const current = backend.projectFileInfo(backend.currentFile());
        const location = current.folderUrl || (recentEntries.length ? recentEntries[0].folderUrl : null);
        if (location) openDialog.currentFolder = location;
        openDialog.open();
    }

    function requestOpen(url) {
        const file = backend.projectFileInfo(url);
        if (!file.exists) {
            backend.reportProjectMessage("找不到该工程文件");
            return;
        }
        requestChange(function() {
            if (backend.openFile(file.url)) remember(backend.currentFile());
        });
    }

    function write(url, continuation, confirmed = false) {
        if (!confirmed && backend.needsMigration(url)) {
            migration.targetFile = url
            migration.pending = continuation || null
            migration.open()
            return
        }
        if (!backend.saveFile(url, confirmed)) return;
        remember(backend.currentFile());
        if (continuation) continuation();
    }

    function save(asNew, continuation) {
        guardPaths(() => saveAfterPaths(asNew,continuation))
    }
    function saveAfterPaths(asNew, continuation) {
        const current = backend.projectFileInfo(backend.currentFile());
        if (!asNew && current.url) {
            write(current.url, continuation);
            return;
        }
        const location = current.folderUrl || (recentEntries.length ? recentEntries[0].folderUrl : null);
        if (location) saveDialog.currentFolder = location;
        saveDialog.selectedFile = current.url || "";
        saveDialog.title = asNew ? "另存工程为" : "保存工程";
        saveDialog.continuation = continuation || null;
        saveDialog.open();
    }

    onAboutToShow: {
        projectStatus = backend.dirty() ? "有未保存的修改"
                      : backend.currentFile().toString() ? "已保存"
                      : "尚未保存为工程文件";
    }

    MenuEntry {
        enabled: false
        selectionHeading: true
        text: project.backend.documentName
        detail: project.projectStatus
        symbol: "file"
        font.weight: Font.DemiBold
    }
    MenuRule {}
    MenuEntry {
        objectName: "projectNew"
        text: "新建工程"
        symbol: "file-plus"
        shortcut: project.shortcutLabel("new")
        onTriggered: project.create()
    }
    MenuEntry {
        text: "打开工程…"
        symbol: "folder-open"
        shortcut: project.shortcutLabel("open")
        onTriggered: project.chooseProjectFile()
    }
    TraceMenu {
        submenu: true
        id: recentMenu
        objectName: "projectRecent"
        title: "最近打开"
        symbol: "clock"
        width: 320
        enabled: project.recentEntries.length > 0

        Instantiator {
            model: project.recentEntries
            delegate: MenuEntry {
                required property var modelData
                required property int index
                objectName: "projectRecent-" + index
                text: modelData.name
                detail: modelData.folder
                symbol: "file"
                onTriggered: project.requestOpen(modelData.url)
            }
            onObjectAdded: (index, item) => recentMenu.insertItem(index, item)
            onObjectRemoved: (index, item) => recentMenu.removeItem(item)
        }
    }
    TraceMenu {
        submenu: true
        id: examplesMenu
        objectName: "projectExamples"
        title: "打开示例"
        symbol: "component"
        width: 264
        enabled: project.exampleEntries.length > 0

        Instantiator {
            model: project.exampleEntries
            delegate: MenuEntry {
                required property var modelData
                required property int index
                objectName: "projectExample-" + index
                text: modelData.name
                symbol: "file"
                onTriggered: {
                    const name = modelData.name;
                    project.requestChange(function() {
                        if (!project.backend.openExample(name))
                            project.backend.reportProjectMessage("示例打开失败");
                    });
                }
            }
            onObjectAdded: (index, item) => examplesMenu.insertItem(index, item)
            onObjectRemoved: (index, item) => examplesMenu.removeItem(item)
        }
    }
    MenuRule {}
    MenuEntry {
        text: "保存工程"
        symbol: "save"
        shortcut: project.shortcutLabel("save")
        onTriggered: project.save(false)
    }
    MenuEntry {
        text: "另存为…"
        symbol: "save-as"
        shortcut: project.shortcutLabel("saveAs")
        onTriggered: project.save(true)
    }
    MenuRule {}
    MenuEntry {
        objectName: "projectExport"
        text: "导出当前画板…"
        symbol: "arrow-up-right"
        onTriggered: project.exportRequested()
    }
    MenuEntry {
        objectName: "projectSettings"
        text: "设置…"
        symbol: "sliders-horizontal"
        shortcut: project.shortcutLabel("settings")
        onTriggered: project.settingsRequested()
    }

    TraceDialog {
        id: migration
        objectName: "projectMigrationPrompt"
        parent: project.parent
        title: "移除旧工程的几何约束？"
        confirmText: "另存为…"
        alternateText: "仍然覆盖"
        cancellable: true
        property url targetFile
        property var pending: null
        contentItem: Text {
            text: "已保留所有画板的图形位置和形状。覆盖原文件后，旧版的几何联动关系将丢失。另存为新文件可以保留原件。"
            font.family: Theme.sans
            font.pixelSize: Theme.labelSize
            color: Theme.ink
            wrapMode: Text.WrapAnywhere
        }
        onAccepted: project.saveAfterPaths(true, pending)
        onAlternateRequested: {
            const action = pending
            close()
            project.write(targetFile, action, true)
        }
        onClosed: Qt.callLater(() => { if (!visible) pending = null })
    }

    TraceDialog {
        id: changePrompt
        parent: project.parent
        objectName: "projectChangePrompt"
        title: "保存当前工程？"
        confirmText: "保存并继续"
        alternateText: "不保存"
        cancellable: true
        property var pending: null

        contentItem: Text {
            text: "「" + project.backend.documentName + "」有未保存的修改。"
            font.family: Theme.sans
            font.pixelSize: Theme.labelSize
            color: Theme.ink
            wrapMode: Text.WrapAnywhere
        }
        onAccepted: {
            const action = pending;
            pending = null;
            if (action) project.save(false, action);
        }
        onAlternateRequested: {
            const action = pending;
            pending = null;
            close();
            if (action) action();
        }
        onClosed: Qt.callLater(() => { if (!visible) pending = null })
    }

    FileDialog {
        id: openDialog
        title: "打开工程"
        nameFilters: [brand.projectFilter]
        onAccepted: project.requestOpen(selectedFile)
    }
    FileDialog {
        id: saveDialog
        fileMode: FileDialog.SaveFile
        defaultSuffix: brand.suffix
        nameFilters: [brand.saveFilter]
        property var continuation: null
        onAccepted: {
            const action = continuation;
            continuation = null;
            project.write(selectedFile, action);
        }
        onRejected: continuation = null
    }
}
