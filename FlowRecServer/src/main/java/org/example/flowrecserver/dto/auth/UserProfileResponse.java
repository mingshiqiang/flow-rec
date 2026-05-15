package org.example.flowrecserver.dto.auth;

import org.example.flowrecserver.model.User;

public class UserProfileResponse {

    private Long id;
    private String username;
    private String displayName;
    private String avatarUrl;
    private boolean wechatBound;

    public UserProfileResponse() {
    }

    public UserProfileResponse(User user) {
        this.id = user.getId();
        this.username = user.getUsername();
        this.displayName = user.getDisplayName();
        this.avatarUrl = user.getAvatarUrl();
        this.wechatBound = user.getWechatOpenid() != null && !user.getWechatOpenid().isBlank();
    }

    public Long getId() {
        return id;
    }

    public void setId(Long id) {
        this.id = id;
    }

    public String getUsername() {
        return username;
    }

    public void setUsername(String username) {
        this.username = username;
    }

    public String getDisplayName() {
        return displayName;
    }

    public void setDisplayName(String displayName) {
        this.displayName = displayName;
    }

    public String getAvatarUrl() {
        return avatarUrl;
    }

    public void setAvatarUrl(String avatarUrl) {
        this.avatarUrl = avatarUrl;
    }

    public boolean isWechatBound() {
        return wechatBound;
    }

    public void setWechatBound(boolean wechatBound) {
        this.wechatBound = wechatBound;
    }
}
