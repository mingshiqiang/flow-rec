package org.example.flowrecserver.service;

import org.example.flowrecserver.config.AuthProperties;
import org.example.flowrecserver.model.User;
import org.springframework.stereotype.Service;
import tools.jackson.databind.JsonNode;
import tools.jackson.databind.json.JsonMapper;

import javax.crypto.Mac;
import javax.crypto.spec.SecretKeySpec;
import java.nio.charset.StandardCharsets;
import java.time.Instant;
import java.util.Base64;

@Service
public class JwtService {

    private static final String HMAC_ALGORITHM = "HmacSHA256";
    private static final Base64.Encoder URL_ENCODER = Base64.getUrlEncoder().withoutPadding();
    private static final Base64.Decoder URL_DECODER = Base64.getUrlDecoder();

    private final AuthProperties properties;
    private final JsonMapper jsonMapper = JsonMapper.builder().build();

    public JwtService(AuthProperties properties) {
        this.properties = properties;
    }

    public String createToken(User user) {
        long expiresAt = Instant.now().getEpochSecond() + tokenTtlSeconds();
        String header = "{\"alg\":\"HS256\",\"typ\":\"JWT\"}";
        String payload = "{"
                + "\"sub\":\"" + escape(user.getUsername()) + "\","
                + "\"uid\":" + user.getId() + ","
                + "\"name\":\"" + escape(displayName(user)) + "\","
                + "\"exp\":" + expiresAt
                + "}";
        String unsigned = encode(header) + "." + encode(payload);
        return unsigned + "." + sign(unsigned);
    }

    public String validateAndGetUsername(String token) {
        try {
            String[] parts = token.split("\\.");
            if (parts.length != 3) {
                return null;
            }
            String unsigned = parts[0] + "." + parts[1];
            if (!constantTimeEquals(sign(unsigned), parts[2])) {
                return null;
            }

            String payload = new String(URL_DECODER.decode(parts[1]), StandardCharsets.UTF_8);
            JsonNode root = jsonMapper.readTree(payload);
            long exp = Long.parseLong(root.path("exp").asString());
            if (Instant.now().getEpochSecond() >= exp) {
                return null;
            }
            return root.path("sub").asString();
        } catch (Exception ignored) {
            return null;
        }
    }

    public long tokenTtlSeconds() {
        return properties.getJwt().getAccessTokenTtl();
    }

    private String sign(String unsigned) {
        try {
            Mac mac = Mac.getInstance(HMAC_ALGORITHM);
            mac.init(new SecretKeySpec(secretBytes(), HMAC_ALGORITHM));
            return URL_ENCODER.encodeToString(mac.doFinal(unsigned.getBytes(StandardCharsets.UTF_8)));
        } catch (Exception e) {
            throw new IllegalStateException("Failed to sign JWT", e);
        }
    }

    private byte[] secretBytes() {
        String secret = properties.getJwt().getSecret();
        if (secret == null || secret.length() < 32) {
            throw new IllegalStateException("auth.jwt.secret must be at least 32 characters");
        }
        return secret.getBytes(StandardCharsets.UTF_8);
    }

    private static String encode(String value) {
        return URL_ENCODER.encodeToString(value.getBytes(StandardCharsets.UTF_8));
    }

    private static boolean constantTimeEquals(String a, String b) {
        byte[] left = a.getBytes(StandardCharsets.UTF_8);
        byte[] right = b.getBytes(StandardCharsets.UTF_8);
        if (left.length != right.length) {
            return false;
        }
        int result = 0;
        for (int i = 0; i < left.length; i++) {
            result |= left[i] ^ right[i];
        }
        return result == 0;
    }

    private static String displayName(User user) {
        return user.getDisplayName() == null || user.getDisplayName().isBlank()
                ? user.getUsername()
                : user.getDisplayName();
    }

    private static String escape(String value) {
        if (value == null) {
            return "";
        }
        return value.replace("\\", "\\\\").replace("\"", "\\\"");
    }
}
