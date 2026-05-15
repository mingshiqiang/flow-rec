import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window
import FlowRecClient

Window {
    id: authDialog
    width: 430
    height: 560
    visible: false
    title: AuthManager.isLoggedIn ? qsTr("User Account") : qsTr("Login / Register")
    flags: Qt.Window | Qt.FramelessWindowHint
    modality: Qt.ApplicationModal
    color: "transparent"

    readonly property bool isDark: SettingsManager.themeMode === 2
                                   || (SettingsManager.themeMode === 0
                                       && Qt.styleHints.colorScheme === Qt.ColorScheme.Dark)
    Material.theme: isDark ? Material.Dark : Material.Light
    Material.accent: Material.Red

    function open() {
        x = Screen.width / 2 - width / 2
        y = Screen.height / 2 - height / 2
        show()
        requestActivate()
    }

    onClosing: AuthManager.cancelWechatLogin()

    Connections {
        target: AuthManager

        function onLoginSucceeded() {
            authDialog.close()
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: 14
        color: authDialog.isDark ? "#1f1f1f" : "#ffffff"
        border.color: authDialog.isDark ? "#3a3a3a" : "#d8dce2"
        clip: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            Rectangle {
                Layout.fillWidth: true
                height: 46
                topLeftRadius: 14
                topRightRadius: 14
                color: authDialog.isDark ? "#151515" : "#f7f8fa"

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: parent.topLeftRadius
                    color: parent.color
                }

                MouseArea {
                    anchors.fill: parent
                    property point pressPos: Qt.point(0, 0)
                    onPressed: (mouse) => { pressPos = Qt.point(mouse.x, mouse.y) }
                    onPositionChanged: (mouse) => {
                        authDialog.x += mouse.x - pressPos.x
                        authDialog.y += mouse.y - pressPos.y
                    }
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 6

                    Label {
                        text: authDialog.title
                        font.pixelSize: 15
                        font.bold: true
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }

                    ToolButton {
                        id: closeButton
                        text: "\u2715"
                        implicitWidth: 36
                        implicitHeight: 36
                        onClicked: authDialog.close()

                        background: Rectangle {
                            color: closeButton.hovered ? "#e81123" : "transparent"
                        }
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: 18
                spacing: 14

                Label {
                    visible: AuthManager.isLoggedIn
                    text: qsTr("Logged in as %1").arg(AuthManager.displayName)
                    font.pixelSize: 16
                    font.bold: true
                    Layout.fillWidth: true
                }

                Button {
                    visible: AuthManager.isLoggedIn
                    text: qsTr("Logout")
                    Layout.fillWidth: true
                    onClicked: {
                        AuthManager.logout()
                        authDialog.close()
                    }
                }

                TabBar {
                    id: authTabs
                    visible: !AuthManager.isLoggedIn
                    Layout.fillWidth: true

                    TabButton { text: qsTr("Login") }
                    TabButton { text: qsTr("Register") }
                    TabButton { text: qsTr("WeChat") }
                }

                StackLayout {
                    visible: !AuthManager.isLoggedIn
                    currentIndex: authTabs.currentIndex
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        spacing: 10

                        TextField {
                            id: loginUsername
                            placeholderText: qsTr("Username")
                            Layout.fillWidth: true
                            enabled: !AuthManager.busy
                        }

                        TextField {
                            id: loginPassword
                            placeholderText: qsTr("Password")
                            echoMode: TextInput.Password
                            Layout.fillWidth: true
                            enabled: !AuthManager.busy
                            Keys.onReturnPressed: AuthManager.login(loginUsername.text, loginPassword.text)
                        }

                        Button {
                            id: loginButton
                            text: AuthManager.busy ? qsTr("Logging in...") : qsTr("Login")
                            Layout.fillWidth: true
                            enabled: !AuthManager.busy
                            onClicked: AuthManager.login(loginUsername.text, loginPassword.text)
                        }

                        Item { Layout.fillHeight: true }
                    }

                    ColumnLayout {
                        spacing: 10

                        TextField {
                            id: registerUsername
                            placeholderText: qsTr("Username, at least 3 characters")
                            Layout.fillWidth: true
                            enabled: !AuthManager.busy
                        }

                        TextField {
                            id: registerPassword
                            placeholderText: qsTr("Password, at least 6 characters")
                            echoMode: TextInput.Password
                            Layout.fillWidth: true
                            enabled: !AuthManager.busy
                        }

                        TextField {
                            id: registerPassword2
                            placeholderText: qsTr("Confirm password")
                            echoMode: TextInput.Password
                            Layout.fillWidth: true
                            enabled: !AuthManager.busy
                            Keys.onReturnPressed: registerButton.doRegister()
                        }

                        Button {
                            id: registerButton
                            text: AuthManager.busy ? qsTr("Registering...") : qsTr("Register")
                            Layout.fillWidth: true
                            enabled: !AuthManager.busy
                            function doRegister() {
                                if (registerPassword.text !== registerPassword2.text) {
                                    localError.text = qsTr("Passwords do not match.")
                                    return
                                }
                                localError.text = ""
                                AuthManager.registerUser(registerUsername.text, registerPassword.text)
                            }
                            onClicked: doRegister()
                        }

                        Item { Layout.fillHeight: true }
                    }

                    ColumnLayout {
                        spacing: 10

                        Label {
                            text: qsTr("Use WeChat to scan the QR code below. If no code is shown, click Refresh.")
                            wrapMode: Text.WordWrap
                            Layout.fillWidth: true
                        }

                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: 300
                            Layout.preferredHeight: 300
                            radius: 8
                            color: authDialog.isDark ? "#202020" : "#f7f7f7"
                            border.color: authDialog.isDark ? "#404040" : "#dddddd"

                            BusyIndicator {
                                anchors.centerIn: parent
                                running: AuthManager.busy && AuthManager.wechatQrImageUrl === ""
                            }

                            Image {
                                anchors.centerIn: parent
                                width: 280
                                height: 280
                                source: AuthManager.wechatQrImageUrl
                                cache: false
                                fillMode: Image.PreserveAspectFit
                                visible: AuthManager.wechatQrImageUrl !== ""
                            }
                        }

                        Button {
                            text: AuthManager.wechatQrImageUrl === "" ? qsTr("Get WeChat QR Code") : qsTr("Refresh QR Code")
                            Layout.fillWidth: true
                            enabled: !AuthManager.busy
                            onClicked: AuthManager.startWechatLogin()
                        }

                        Label {
                            text: AuthManager.wechatQrImageUrl === ""
                                  ? qsTr("Waiting for QR code.")
                                  : qsTr("Waiting for WeChat confirmation...")
                            horizontalAlignment: Text.AlignHCenter
                            Layout.fillWidth: true
                        }

                        Item { Layout.fillHeight: true }
                    }
                }

                Label {
                    id: localError
                    text: AuthManager.errorMessage
                    visible: text !== ""
                    color: "#e94a3f"
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
        }
    }
}
