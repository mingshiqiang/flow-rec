package org.example.flowrecserver.config;

import org.springframework.boot.context.properties.ConfigurationProperties;

@ConfigurationProperties(prefix = "auth")
public class AuthProperties {

    private Jwt jwt = new Jwt();

    public Jwt getJwt() {
        return jwt;
    }

    public void setJwt(Jwt jwt) {
        this.jwt = jwt;
    }

    public static class Jwt {
        private String secret;
        private long accessTokenTtl = 86400;

        public String getSecret() {
            return secret;
        }

        public void setSecret(String secret) {
            this.secret = secret;
        }

        public long getAccessTokenTtl() {
            return accessTokenTtl;
        }

        public void setAccessTokenTtl(long accessTokenTtl) {
            this.accessTokenTtl = accessTokenTtl;
        }
    }
}
