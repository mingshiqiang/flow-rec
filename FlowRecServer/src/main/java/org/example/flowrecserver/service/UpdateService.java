package org.example.flowrecserver.service;

import org.example.flowrecserver.config.UpdateProperties;
import org.example.flowrecserver.dto.UpdateCheckResponse;
import org.springframework.stereotype.Service;
import tools.jackson.databind.JsonNode;
import tools.jackson.databind.json.JsonMapper;

import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.util.Arrays;

@Service
public class UpdateService {

    private static final String VERSION_FILE = "version.json";

    private final UpdateProperties props;
    private final JsonMapper jsonMapper = JsonMapper.builder().build();

    public UpdateService(UpdateProperties props) {
        this.props = props;
    }

    public UpdateCheckResponse checkForUpdate(String platform, String currentVersion) throws IOException {
        Path versionFile = Paths.get(props.getInstallerDir()).resolve(VERSION_FILE);
        JsonNode root = jsonMapper.readTree(Files.readString(versionFile));

        String key = normalizePlatform(platform);
        JsonNode node = root.path(key);

        String latestVersion = node.path("version").asString();
        String filename = node.path("filename").asString();
        String releaseNotes = node.path("releaseNotes").asString();
        boolean mandatory = node.path("mandatory").booleanValue(false);

        boolean available = isNewer(latestVersion, currentVersion);
        String downloadUrl = available
                ? props.getDownloadBaseUrl() + "?platform=" + platform + "&filename=" + filename
                : null;

        return new UpdateCheckResponse(latestVersion, available, downloadUrl, filename,
                releaseNotes, mandatory);
    }

    private String normalizePlatform(String platform) {
        return switch (platform.toLowerCase()) {
            case "linux" -> "linux";
            case "macos" -> "macos";
            default -> "windows";
        };
    }

    // Returns true when latest > current (semantic version comparison)
    private boolean isNewer(String latest, String current) {
        int[] l = parseVersion(latest);
        int[] c = parseVersion(current);
        for (int i = 0; i < Math.min(l.length, c.length); i++) {
            if (l[i] > c[i]) return true;
            if (l[i] < c[i]) return false;
        }
        return l.length > c.length;
    }

    private int[] parseVersion(String v) {
        return Arrays.stream(v.split("\\."))
                .mapToInt(Integer::parseInt)
                .toArray();
    }
}
