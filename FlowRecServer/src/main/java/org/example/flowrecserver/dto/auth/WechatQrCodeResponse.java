package org.example.flowrecserver.dto.auth;

public class WechatQrCodeResponse {

    private String state;
    private String qrImageUrl;
    private long expiresIn;

    public WechatQrCodeResponse() {
    }

    public WechatQrCodeResponse(String state, String qrImageUrl, long expiresIn) {
        this.state = state;
        this.qrImageUrl = qrImageUrl;
        this.expiresIn = expiresIn;
    }

    public String getState() {
        return state;
    }

    public void setState(String state) {
        this.state = state;
    }

    public String getQrImageUrl() {
        return qrImageUrl;
    }

    public void setQrImageUrl(String qrImageUrl) {
        this.qrImageUrl = qrImageUrl;
    }

    public long getExpiresIn() {
        return expiresIn;
    }

    public void setExpiresIn(long expiresIn) {
        this.expiresIn = expiresIn;
    }
}
