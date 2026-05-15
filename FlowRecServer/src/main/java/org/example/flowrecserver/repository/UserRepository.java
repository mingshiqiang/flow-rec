package org.example.flowrecserver.repository;

import org.example.flowrecserver.model.User;
import org.springframework.data.jpa.repository.JpaRepository;

import java.util.Optional;

public interface UserRepository extends JpaRepository<User, Long> {

    Optional<User> findByUsername(String username);

    Optional<User> findByWechatOpenid(String wechatOpenid);

    Optional<User> findByWechatUnionid(String wechatUnionid);

    boolean existsByUsername(String username);
}
