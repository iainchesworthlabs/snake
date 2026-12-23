// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The Developer screen, from About: the switch that starts Tracy's profiler, what the profiler is doing, and the switch
// that has the next launch wait for Tracy to connect (docs/profiling.md). About lists it in a Debug and a TestFlight
// build, and in the others only after five taps on the version. Its words are not translated, like the details for a bug
// report on About: they are for whoever works on the game.
FocusScope {
    id: root

    required property DeveloperModel developer

    readonly property string statusText: {
        switch (root.developer.profilingStatus) {
        case "connected":
            return "Connected to Tracy.";
        case "listening":
            return "Running. In Tracy on a computer on this network, connect to:";
        case "stopping":
            return "Off from the next time the game opens. Tracy cannot stop while the game runs.";
        default:
            return "Off. When on, Tracy on a computer on this network can read how long the game takes to do things.";
        }
    }

    // The player left the screen: About shows next.
    signal closed

    onVisibleChanged: {
        if (visible)
            (root.developer.profilingAvailable ? profilingToggle : backButton).forceActiveFocus();
    }

    Accessible.role: Accessible.Pane
    Accessible.name: "Developer"

    Keys.onEscapePressed: root.closed()

    Timer {
        interval: 1000
        repeat: true
        running: root.visible
        triggeredOnStart: true
        onTriggered: root.developer.refresh()
    }

    component Note: Text {
        width: parent.width
        wrapMode: Text.WordWrap
        color: Theme.ink
        font.pixelSize: 14
        font.weight: Font.Medium
    }

    PhonePage {
        id: page

        landscapeLayout: true

        ToyButton {
            id: backButton

            objectName: "developerBackButton"
            x: Theme.mirrored(15, width, page.pageWidth)
            y: page.landscape ? 10 : 28
            width: page.landscape ? 42 : 46
            height: page.landscape ? 42 : 46
            radius: 10
            text: LayoutMirroring.enabled ? ">" : "<"
            fontSize: 24
            Accessible.name: qsTr("Back")
            onClicked: root.closed()
        }

        ShadowText {
            x: Theme.mirrored(page.landscape ? 66 : 74, width, page.pageWidth)
            maxWidth: 300
            y: page.landscape ? 8 : 26
            offset: 3
            pixelSize: page.landscape ? 30 : 34
            text: "Developer"
        }

        Item {
            x: 15
            y: page.landscape ? 62 : 100
            width: page.pageWidth - 30
            height: panel.height + 6

            Rectangle {
                y: 6
                width: parent.width
                height: panel.height
                radius: 18
                color: Theme.shadow
            }

            Rectangle {
                id: panel

                width: parent.width
                height: column.height + 32
                radius: 18
                color: Theme.surface
                border.width: 4
                border.color: Theme.ink

                Column {
                    id: column

                    x: 22
                    y: 16
                    width: parent.width - 44
                    spacing: 8

                    ToggleSwitch {
                        id: profilingToggle

                        objectName: "profilingToggle"
                        visible: root.developer.profilingAvailable
                        width: parent.width
                        text: "Profiling"
                        checked: root.developer.profilingOn
                        focus: true
                        onClicked: root.developer.profilingOn = !root.developer.profilingOn
                    }

                    Note {
                        objectName: "profilingStatus"
                        visible: root.developer.profilingAvailable
                        text: root.statusText
                    }

                    // In the squares of a score: the font of the game draws a 2 and a 3 much like an 8. An IPv6 address has
                    // letters, which the squares do not.
                    Flow {
                        objectName: "profilerAddresses"
                        visible: root.developer.profilingAvailable && root.developer.profilingStatus !== "off"
                        width: parent.width
                        spacing: 12

                        Repeater {
                            model: root.developer.addresses

                            Item {
                                id: address

                                required property string modelData
                                readonly property bool squares: !modelData.includes(":")

                                // Wide enough that two addresses do not read as one.
                                width: (squares ? digits.width : letters.width) + 16
                                height: squares ? digits.height : letters.height

                                PixelNumber {
                                    id: digits

                                    visible: address.squares
                                    cell: 3
                                    text: address.modelData
                                }

                                Text {
                                    id: letters

                                    visible: !address.squares
                                    color: Theme.ink
                                    font.pixelSize: 16
                                    font.weight: Font.Medium
                                    text: address.modelData
                                }
                            }
                        }

                        Note {
                            visible: root.developer.addresses.length === 0
                            text: "This device is on no network."
                        }
                    }

                    ToggleSwitch {
                        objectName: "launchWaitToggle"
                        visible: root.developer.profilingAvailable
                        width: parent.width
                        text: "Wait for Tracy"
                        checked: root.developer.waitNextLaunch
                        onClicked: root.developer.waitNextLaunch = !root.developer.waitNextLaunch
                    }

                    Note {
                        visible: root.developer.profilingAvailable
                        text: "The next time the game opens, it waits up to " + root.developer.launchWaitSeconds + " seconds for Tracy to connect, so the whole start is recorded. Once only."
                    }

                    Note {
                        visible: root.developer.profilingAvailable
                        text: "Tracy reads timings and details of this device. Nothing goes to the internet."
                    }

                    Note {
                        objectName: "noProfiler"
                        visible: !root.developer.profilingAvailable
                        text: "This build has no profiler."
                    }
                }
            }
        }
    }
}
