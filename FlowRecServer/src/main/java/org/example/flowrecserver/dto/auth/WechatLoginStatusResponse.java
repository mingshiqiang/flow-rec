package org.example.flowrecserver.dto.auth;

public class WechatLoginStatusResponse {

    private String status;
    private AuthResponse auth;

    public WechatLoginStatusResponse() {
    }

    public WechatLoginStatusResponse(String status, AuthResponse auth) {
        this.status = status;
        this.auth = auth;
    }

    public String getStatus() {
        return status;
    }

    public void setStatus(String status) {
        this.status = status;
    }

    public AuthResponse getAuth() {
        return auth;
    }

    public void setAuth(AuthResponse auth) {
        this.auth = auth;
    }
}
