import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects
import Qt.labs.folderlistmodel

ApplicationWindow {
    id: win
    visible: true
    width: 1280; height: 420
    color: "transparent"
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    title: "Tapet"

    property string wallDir: Qt.resolvedUrl("file://" + (Qt.application.arguments.length > 1 ? "" : ""))
    property string wpDir: ""
    property int current: 0
    property string filter: "All"

    Component.onCompleted: {
        // wpDir passed as env or arg
        var args = Qt.application.arguments
        for (var i=0;i<args.length;i++) if (args[i].startsWith("--dir=")) wpDir = args[i].slice(6)
        if (!wpDir) wpDir = StandardPaths.writableLocation ? "" : ""
    }
    // simpler: use process to get dir
    Process { id: getDir; command: ["sh","-c","echo $HOME/wallpapers"]; running: true
        stdout: SplitParser { onRead: line => { win.wpDir = line.trim(); folder.folder = "file://" + win.wpDir } }
    }

    property var items: []
    function rebuild() {
        var arr = []
        for (var i=0;i<folder.count;i++) {
            var n = folder.get(i,"fileName"); var u = folder.get(i,"fileUrl").toString()
            var ext = n.split('.').pop().toLowerCase()
            var isVid = ["mp4","mkv","webm","mov","avi","m4v","gif"].indexOf(ext)>=0
            var isImg = ["png","jpg","jpeg","webp","bmp","avif","jxl","tiff"].indexOf(ext)>=0
            if (!isVid && !isImg) continue
            if (filter==="Images" && !isImg) continue
            if (filter==="Videos" && !isVid) continue
            if (search.text.length>0 && n.toLowerCase().indexOf(search.text.toLowerCase())<0) continue
            arr.push({name:n, url:u, path:decodeURIComponent(u.replace("file://","")), video:isVid})
        }
        items = arr
        if (current >= items.length) current = Math.max(0, items.length-1)
    }

    FolderListModel { id: folder; showDirs:false; nameFilters:["*"]; onCountChanged: rebuild(); onStatusChanged: if(status==FolderListModel.Ready) rebuild() }

    Rectangle {
        anchors.fill: parent
        radius: 20
        color: "#E6101318"
        border.color: "#30363d"
        border.width: 1

        ColumnLayout {
            anchors.fill: parent; anchors.margins: 20; spacing: 12

            RowLayout {
                Layout.fillWidth: true; spacing: 12
                Text { text: "TAPET"; color:"#f0f6fc"; font.pixelSize:24; font.weight:800; font.letterSpacing:1 }
                Text { text: win.wpDir; color:"#7d8590"; font.pixelSize:12; Layout.fillWidth:true; elide:Text.ElideMiddle }
                Repeater { model: ["All","Images","Videos"]
                    Rectangle { width: t.implicitWidth+24; height:34; radius:10
                        color: win.filter===modelData ? "#1f6feb" : "#21262d"
                        border.color: win.filter===modelData ? "#58a6ff" : "#30363d"
                        Text { id:t; anchors.centerIn:parent; text:modelData; color: win.filter===modelData?"#fff":"#c9d1d9"; font.pixelSize:12; font.weight:600 }
                        MouseArea { anchors.fill:parent; cursorShape:Qt.PointingHandCursor; onClicked:{win.filter=modelData; rebuild()} }
                    }
                }
                Rectangle { width: 240; height:34; radius:10; color:"#161b22"; border.color: search.activeFocus?"#58a6ff":"#30363d"
                    TextInput { id:search; anchors.fill:parent; anchors.margins:10; color:"#e6edf3"; font.pixelSize:12; verticalAlignment:TextInput.AlignVCenter; onTextChanged: rebuild()
                        Text { visible:!parent.text; text:"Search..."; color:"#7d8590"; anchors.verticalCenter:parent.verticalCenter }
                    }
                }
            }

            ListView {
                id: lv
                Layout.fillWidth: true; Layout.fillHeight: true
                orientation: ListView.Horizontal
                model: win.items
                spacing: 18
                clip: true
                currentIndex: win.current
                highlightRangeMode: ListView.StrictlyEnforceRange
                preferredHighlightBegin: width/2 - 170
                preferredHighlightEnd: width/2 + 170
                highlightMoveDuration: 250

                delegate: Item {
                    id: del
                    width: ListView.isCurrentItem ? 340 : 240
                    height: ListView.view.height
                    property bool active: ListView.isCurrentItem
                    Behavior on width { NumberAnimation { duration:220; easing.type:Easing.OutCubic } }
                    scale: active ? 1.0 : 0.92
                    opacity: active ? 1.0 : 0.72
                    Behavior on scale { NumberAnimation { duration:220; easing.type:Easing.OutCubic } }
                    Behavior on opacity { NumberAnimation { duration:220 } }
                    z: active ? 2 : 1

                    Rectangle {
                        anchors.centerIn: parent
                        width: parent.width - 8; height: parent.height - 16
                        radius: 16; color:"#161b22"; border.color: active?"#58a6ff":"#30363d"; border.width: active?2:1
                        clip: true
                        layer.enabled: true
                        layer.effect: MultiEffect { shadowEnabled:true; shadowColor:"#80000000"; shadowBlur:0.8; shadowVerticalOffset:8 }

                        Image {
                            anchors.fill: parent; anchors.margins: 0
                            fillMode: Image.PreserveAspectCrop
                            source: modelData.video ? "" : modelData.url
                            asynchronous: true; cache: true
                            visible: !modelData.video
                        }
                        Rectangle { anchors.fill:parent; visible:modelData.video
                            gradient: Gradient { GradientStop{position:0;color:"#1f2937"} GradientStop{position:1;color:"#0f172a"} }
                            Text { anchors.centerIn:parent; text:"▶ VIDEO"; color:"#79c0ff"; font.pixelSize:22; font.weight:800 }
                        }
                        Rectangle { anchors.left:parent.left; anchors.top:parent.top; anchors.margins:10; radius:8; color:"#B30f1115"; border.color:"#3058a6ff"; height:22; width:bt.implicitWidth+14
                            Text{ id:bt; anchors.centerIn:parent; text:modelData.video?"VIDEO":"IMG"; color:"#58a6ff"; font.pixelSize:10; font.weight:700 }
                        }
                        Rectangle { anchors.left:parent.left; anchors.right:parent.right; anchors.bottom:parent.bottom; height:46
                            gradient: Gradient { GradientStop{position:0;color:"transparent"} GradientStop{position:1;color:"#D0101318"} }
                        }
                        Text { anchors.left:parent.left; anchors.right:parent.right; anchors.bottom:parent.bottom; anchors.margins:12
                            text:modelData.name; color:"#f0f6fc"; font.pixelSize:12; font.weight:600; elide:Text.ElideMiddle }
                    }
                    MouseArea { anchors.fill:parent; cursorShape:Qt.PointingHandCursor
                        onClicked: { win.current=index; lv.currentIndex=index }
                        onDoubleClicked: applyWallpaper(modelData.path)
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Text { text: items.length + " wallpapers  •  Enter/Double-click to apply  •  Esc to close"; color:"#7d8590"; font.pixelSize:11 }
                Item { Layout.fillWidth:true }
                Rectangle { width:88; height:34; radius:10; color:"#21262d"; border.color:"#30363d"
                    Text{anchors.centerIn:parent;text:"Close";color:"#c9d1d9";font.pixelSize:12}
                    MouseArea{anchors.fill:parent;onClicked:Qt.quit()}
                }
                Rectangle { width:96; height:34; radius:10; color:"#1f6feb"; border.color:"#58a6ff"
                    Text{anchors.centerIn:parent;text:"Apply";color:"#fff";font.pixelSize:12;font.weight:700}
                    MouseArea{anchors.fill:parent;onClicked: if(items.length>0) applyWallpaper(items[win.current].path)}
                }
            }
        }
    }

    Process { id: setter; }
    function applyWallpaper(path) {
        setter.command = ["tapet","set", path]
        setter.running = true
    }

    Shortcut { sequence:"Escape"; onActivated: Qt.quit() }
    Shortcut { sequence:"Return"; onActivated: if(items.length>0) applyWallpaper(items[win.current].path) }
    Shortcut { sequence:"Right"; onActivated: { if(win.current<items.length-1){win.current++; lv.currentIndex=win.current} } }
    Shortcut { sequence:"Left"; onActivated: { if(win.current>0){win.current--; lv.currentIndex=win.current} } }
}
