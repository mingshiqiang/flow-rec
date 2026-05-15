package org.example.flowrecserver.service;

import org.example.flowrecserver.config.WechatProperties;
import org.example.flowrecserver.dto.auth.AuthResponse;
import org.example.flowrecserver.dto.auth.WechatLoginStatusResponse;
import org.example.flowrecserver.dto.auth.WechatQrCodeResponse;
import org.example.flowrecserver.model.User;
import org.example.flowrecserver.model.WechatLoginState;
import org.example.flowrecserver.model.WechatLoginStatus;
import org.example.flowrecserver.repository.UserRepository;
import org.example.flowrecserver.repository.WechatLoginStateRepository;
import org.springframework.http.HttpStatus;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;
import org.springframework.web.server.ResponseStatusException;
import tools.jackson.databind.JsonNode;
import tools.jackson.databind.json.JsonMapper;

import java.io.IOException;
import java.net.URI;
import java.net.URLEncoder;
import java.net.http.HttpClient;
import java.net.http.HttpRequest;
import java.net.http.HttpResponse;
import java.nio.charset.StandardCharsets;
import java.time.Instant;
import java.util.Optional;
import java.util.UUID;

@Service
public class WechatAuthService {

    private static final String QRCONNECT_URL = "https://open.weixin.qq.com/connect/qrconnect";
    private static final String ACCESS_TOKEN_URL = "https://api.weixin.qq.com/sns/oauth2/access_token";
    private static final String USERINFO_URL = "https://api.weixin.qq.com/sns/userinfo";

    private final WechatProperties properties;
    private final WechatLoginStateRepository stateRepository;
    private final UserRepository userRepository;
    private final AuthService authService;
    private final HttpClient httpClient = HttpClient.newHttpClient();
    private final JsonMapper jsonMapper = JsonMapper.builder().build();

    public WechatAuthService(WechatProperties properties,
                             WechatLoginStateRepository stateRepository,
                             UserRepository userRepository,
                             AuthService authService) {
        this.properties = properties;
        this.stateRepository = stateRepository;
        this.userRepository = userRepository;
        this.authService = authService;
    }

    @Transactional
    public WechatQrCodeResponse createQrCode(String requestBaseUrl) {
        ensureConfigured();

        String stateValue = UUID.randomUUID().toString().replace("-", "");
        WechatLoginState state = new WechatLoginState();
        state.setState(stateValue);
        state.setExpiresAt(Instant.now().plusSeconds(properties.getStateTtl()));
        stateRepository.save(state);

        String qrImageUrl = requestBaseUrl + "/api/v1/auth/wechat/qrcode/image?state=" + stateValue;
        return new WechatQrCodeResponse(stateValue, qrImageUrl, properties.getStateTtl());
    }

    @Transactional(readOnly = true)
    public String buildWechatLoginUrl(String state) {
        WechatLoginState loginState = getState(state);
        if (isExpired(loginState)) {
            throw new ResponseStatusException(HttpStatus.GONE, "二维码已过期");
        }

        return QRCONNECT_URL
                + "?appid=" + encode(properties.getAppId())
                + "&redirect_uri=" + encode(properties.getRedirectUri())
                + "&response_type=code"
                + "&scope=snsapi_login"
                + "&state=" + encode(state)
                + "#wechat_redirect";
    }

    @Transactional
    public void handleCallback(String code, String stateValue) {
        WechatLoginState state = getState(stateValue);
        if (isExpired(state)) {
            state.setStatus(WechatLoginStatus.EXPIRED);
            stateRepository.save(state);
            throw new ResponseStatusException(HttpStatus.GONE, "二维码已过期");
        }
        if (state.getStatus() == WechatLoginStatus.CONFIRMED) {
            return;
        }

        WechatToken token = fetchAccessToken(code);
        WechatUserInfo userInfo = fetchUserInfo(token.accessToken(), token.openid());
        User user = findOrCreateWechatUser(token.openid(), token.unionid(), userInfo);
        AuthResponse auth = authService.buildAuthResponse(user);

        state.setUser(user);
        state.setToken(auth.getToken());
        state.setStatus(WechatLoginStatus.CONFIRMED);
        stateRepository.save(state);
    }

    @Transactional
    public WechatLoginStatusResponse getStatus(String stateValue) {
        WechatLoginState state = getState(stateValue);
        if (isExpired(state)) {
            state.setStatus(WechatLoginStatus.EXPIRED);
            stateRepository.save(state);
            return new WechatLoginStatusResponse("EXPIRED", null);
        }
        if (state.getStatus() != WechatLoginStatus.CONFIRMED || state.getUser() == null) {
            return new WechatLoginStatusResponse("PENDING", null);
        }
        AuthResponse auth = new AuthResponse(
                state.getToken(),
                authService.buildAuthResponse(state.getUser()).getExpiresIn(),
                authService.buildAuthResponse(state.getUser()).getUser());
        return new WechatLoginStatusResponse("CONFIRMED", auth);
    }

    private User findOrCreateWechatUser(String openid, String unionid, WechatUserInfo info) {
        Optional<User> byOpenid = userRepository.findByWechatOpenid(openid);
        if (byOpenid.isPresent()) {
            return updateWechatProfile(byOpenid.get(), unionid, info);
        }
        if (unionid != null && !unionid.isBlank()) {
            Optional<User> byUnionid = userRepository.findByWechatUnionid(unionid);
            if (byUnionid.isPresent()) {
                User user = byUnionid.get();
                user.setWechatOpenid(openid);
                return updateWechatProfile(user, unionid, info);
            }
        }

        User user = new User();
        user.setUsername(uniqueWechatUsername(openid));
        user.setWechatOpenid(openid);
        user.setWechatUnionid(unionid);
        user.setDisplayName(info.nickname() == null || info.nickname().isBlank()
                ? "微信用户"
                : info.nickname());
        user.setAvatarUrl(info.avatarUrl());
        return userRepository.save(user);
    }

    private User updateWechatProfile(User user, String unionid, WechatUserInfo info) {
        if (unionid != null && !unionid.isBlank()) {
            user.setWechatUnionid(unionid);
        }
        if (info.nickname() != null && !info.nickname().isBlank()) {
            user.setDisplayName(info.nickname());
        }
        if (info.avatarUrl() != null && !info.avatarUrl().isBlank()) {
            user.setAvatarUrl(info.avatarUrl());
        }
        return userRepository.save(user);
    }

    private WechatToken fetchAccessToken(String code) {
        String url = ACCESS_TOKEN_URL
                + "?appid=" + encode(properties.getAppId())
                + "&secret=" + encode(properties.getAppSecret())
                + "&code=" + encode(code)
                + "&grant_type=authorization_code";
        JsonNode root = getJson(url);
        String errcode = root.path("errcode").asString();
        if (errcode != null && !errcode.isBlank() && !"0".equals(errcode)) {
            throw new ResponseStatusException(HttpStatus.BAD_GATEWAY,
                    "微信授权失败: " + root.path("errmsg").asString());
        }
        String accessToken = root.path("access_token").asString();
        String openid = root.path("openid").asString();
        String unionid = root.path("unionid").asString();
        if (accessToken.isBlank() || openid.isBlank()) {
            throw new ResponseStatusException(HttpStatus.BAD_GATEWAY, "微信授权响应缺少 access_token 或 openid");
        }
        return new WechatToken(accessToken, openid, unionid);
    }

    private WechatUserInfo fetchUserInfo(String accessToken, String openid) {
        String url = USERINFO_URL
                + "?access_token=" + encode(accessToken)
                + "&openid=" + encode(openid)
                + "&lang=zh_CN";
        JsonNode root = getJson(url);
        String errcode = root.path("errcode").asString();
        if (errcode != null && !errcode.isBlank() && !"0".equals(errcode)) {
            throw new ResponseStatusException(HttpStatus.BAD_GATEWAY,
                    "获取微信用户信息失败: " + root.path("errmsg").asString());
        }
        return new WechatUserInfo(
                root.path("nickname").asString(),
                root.path("headimgurl").asString());
    }

    private JsonNode getJson(String url) {
        try {
            HttpRequest request = HttpRequest.newBuilder(URI.create(url)).GET().build();
            HttpResponse<String> response = httpClient.send(request, HttpResponse.BodyHandlers.ofString());
            return jsonMapper.readTree(response.body());
        } catch (IOException e) {
            throw new ResponseStatusException(HttpStatus.BAD_GATEWAY, "微信接口响应解析失败", e);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
            throw new ResponseStatusException(HttpStatus.BAD_GATEWAY, "微信接口请求被中断", e);
        }
    }

    private WechatLoginState getState(String state) {
        return stateRepository.findByState(state)
                .orElseThrow(() -> new ResponseStatusException(HttpStatus.NOT_FOUND, "扫码会话不存在"));
    }

    private boolean isExpired(WechatLoginState state) {
        return Instant.now().isAfter(state.getExpiresAt());
    }

    private void ensureConfigured() {
        if (isBlank(properties.getAppId())
                || isBlank(properties.getAppSecret())
                || isBlank(properties.getRedirectUri())) {
            throw new ResponseStatusException(HttpStatus.INTERNAL_SERVER_ERROR, "微信开放平台配置不完整");
        }
    }

    private String uniqueWechatUsername(String openid) {
        String base = "wx_" + openid;
        String candidate = base;
        int suffix = 1;
        while (userRepository.existsByUsername(candidate)) {
            candidate = base + "_" + suffix++;
        }
        return candidate;
    }

    private static boolean isBlank(String value) {
        return value == null || value.isBlank();
    }

    private static String encode(String value) {
        return URLEncoder.encode(value, StandardCharsets.UTF_8);
    }

    private record WechatToken(String accessToken, String openid, String unionid) {
    }

    private record WechatUserInfo(String nickname, String avatarUrl) {
    }
}
