package org.example.flowrecserver.controller;

import jakarta.servlet.http.HttpServletRequest;
import jakarta.validation.Valid;
import org.example.flowrecserver.dto.auth.AuthResponse;
import org.example.flowrecserver.dto.auth.LoginRequest;
import org.example.flowrecserver.dto.auth.RegisterRequest;
import org.example.flowrecserver.dto.auth.UserProfileResponse;
import org.example.flowrecserver.dto.auth.WechatLoginStatusResponse;
import org.example.flowrecserver.dto.auth.WechatQrCodeResponse;
import org.example.flowrecserver.service.AuthService;
import org.example.flowrecserver.service.QrCodeService;
import org.example.flowrecserver.service.WechatAuthService;
import org.springframework.http.MediaType;
import org.springframework.http.ResponseEntity;
import org.springframework.security.core.Authentication;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RequestParam;
import org.springframework.web.bind.annotation.RestController;

@RestController
@RequestMapping("/api/v1/auth")
public class AuthController {

    private final AuthService authService;
    private final WechatAuthService wechatAuthService;
    private final QrCodeService qrCodeService;

    public AuthController(AuthService authService,
                          WechatAuthService wechatAuthService,
                          QrCodeService qrCodeService) {
        this.authService = authService;
        this.wechatAuthService = wechatAuthService;
        this.qrCodeService = qrCodeService;
    }

    @PostMapping("/register")
    public AuthResponse register(@Valid @RequestBody RegisterRequest request) {
        return authService.register(request);
    }

    @PostMapping("/login")
    public AuthResponse login(@Valid @RequestBody LoginRequest request) {
        return authService.login(request);
    }

    @GetMapping("/me")
    public UserProfileResponse me(Authentication authentication) {
        return authService.currentUser(authentication.getName());
    }

    @PostMapping("/wechat/qrcode")
    public WechatQrCodeResponse wechatQrCode(HttpServletRequest request) {
        return wechatAuthService.createQrCode(requestBaseUrl(request));
    }

    @GetMapping(value = "/wechat/qrcode/image", produces = MediaType.IMAGE_PNG_VALUE)
    public byte[] wechatQrCodeImage(@RequestParam String state) {
        String loginUrl = wechatAuthService.buildWechatLoginUrl(state);
        return qrCodeService.createPng(loginUrl, 280);
    }

    @GetMapping("/wechat/callback")
    public ResponseEntity<String> wechatCallback(@RequestParam String code,
                                                 @RequestParam String state) {
        wechatAuthService.handleCallback(code, state);
        return ResponseEntity.ok("微信登录成功，请返回 FlowRec 客户端。");
    }

    @GetMapping("/wechat/status")
    public WechatLoginStatusResponse wechatStatus(@RequestParam String state) {
        return wechatAuthService.getStatus(state);
    }

    private static String requestBaseUrl(HttpServletRequest request) {
        String scheme = forwardedOrDefault(request, "X-Forwarded-Proto", request.getScheme());
        String host = forwardedOrDefault(request, "X-Forwarded-Host", request.getServerName());
        String portHeader = request.getHeader("X-Forwarded-Port");
        if (host.contains(":")) {
            return scheme + "://" + host;
        }
        int port = portHeader == null || portHeader.isBlank()
                ? request.getServerPort()
                : Integer.parseInt(portHeader);
        boolean defaultPort = ("http".equalsIgnoreCase(scheme) && port == 80)
                || ("https".equalsIgnoreCase(scheme) && port == 443);
        return defaultPort ? scheme + "://" + host : scheme + "://" + host + ":" + port;
    }

    private static String forwardedOrDefault(HttpServletRequest request, String header, String defaultValue) {
        String value = request.getHeader(header);
        return value == null || value.isBlank() ? defaultValue : value;
    }
}
