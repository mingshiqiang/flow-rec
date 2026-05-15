package org.example.flowrecserver.repository;

import org.example.flowrecserver.model.WechatLoginState;
import org.springframework.data.jpa.repository.JpaRepository;

import java.util.Optional;

public interface WechatLoginStateRepository extends JpaRepository<WechatLoginState, Long> {

    Optional<WechatLoginState> findByState(String state);
}
