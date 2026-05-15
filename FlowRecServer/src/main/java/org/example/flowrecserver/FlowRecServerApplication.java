package org.example.flowrecserver;

import org.example.flowrecserver.config.AuthProperties;
import org.example.flowrecserver.config.UpdateProperties;
import org.example.flowrecserver.config.WechatProperties;
import org.springframework.boot.SpringApplication;
import org.springframework.boot.autoconfigure.SpringBootApplication;
import org.springframework.boot.context.properties.EnableConfigurationProperties;

@SpringBootApplication
@EnableConfigurationProperties({UpdateProperties.class, AuthProperties.class, WechatProperties.class})
public class FlowRecServerApplication {

    public static void main(String[] args) {
        SpringApplication.run(FlowRecServerApplication.class, args);
    }

}
