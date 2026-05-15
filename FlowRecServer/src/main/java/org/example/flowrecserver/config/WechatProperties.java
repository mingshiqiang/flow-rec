package org.example.flowrecserver.config;

import org.springframework.boot.context.properties.ConfigurationProperties;

@ConfigurationProperties(prefix = "wechat")
public class WechatProperties {

    private String appId;
    private String appSecret;
    private String redirectUri;
    private long stateTtl = 300;

    public String getAppId() {
        return appId;
    }

    public void setAppId(String appId) {
        this.appId = appId;
    }

    public String getAppSecret() {
        return appSecret;
    }

    public void setAppSecret(String appSecret) {
        this.appSecret = appSecret;
    }

    public String getRedirectUri() {
        return redirectUri;
    }

    public void setRedirectUri(String redirectUri) {
        this.redirectUri = redirectUri;
    }

    public long getStateTtl() {
        return stateTtl;
    }

    public void setStateTtl(long stateTtl) {
        this.stateTtl = stateTtl;
    }
}
