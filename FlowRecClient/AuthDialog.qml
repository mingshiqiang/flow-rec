import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import FlowRecClient

Dialog {
    id: authDialog
    modal: true
    title: AuthManager.isLoggedIn ? qsTr("User Account") : qsTr("Login / Register")
    popupType: Popup.Window
    width: 430
    height: 560
    standardButtons: Dialog.Close

    onClosed: AuthManager.cancelWechatLogin()

    Connections {
        target: AuthManager

        function onLoginSucceeded() {
            authDialog.close()
        }
    }

    contentItem: ColumnLayout {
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
                    color: Material.theme === Material.Dark ? "#202020" : "#f7f7f7"
                    border.color: Material.theme === Material.Dark ? "#404040" : "#dddddd"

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
