package org.example.flowrecserver.controller;

import org.example.flowrecserver.config.UpdateProperties;
import org.example.flowrecserver.dto.UpdateCheckResponse;
import org.example.flowrecserver.service.UpdateService;
import org.springframework.core.io.Resource;
import org.springframework.core.io.UrlResource;
import org.springframework.http.HttpHeaders;
import org.springframework.http.MediaType;
import org.springframework.http.ResponseEntity;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RequestParam;
import org.springframework.web.bind.annotation.RestController;

import java.io.IOException;
import java.net.MalformedURLException;
import java.nio.file.Path;
import java.nio.file.Paths;

@RestController
@RequestMapping("/api/v1/update")
public class UpdateController {

    private final UpdateService updateService;
    private final UpdateProperties props;

    public UpdateController(UpdateService updateService, UpdateProperties props) {
        this.updateService = updateService;
        this.props = props;
    }

    @GetMapping("/check")
    public ResponseEntity<?> check(
            @RequestParam String platform,
            @RequestParam String currentVersion) {
        try {
            UpdateCheckResponse response = updateService.checkForUpdate(platform, currentVersion);
            return ResponseEntity.ok(response);
        } catch (IOException e) {
            return ResponseEntity.internalServerError().body("Failed to read version info: " + e.getMessage());
        }
    }

    // GET /api/v1/update/download?platform=windows&filename=FlowRec-windows-setup.exe
    @GetMapping("/download")
    public ResponseEntity<Resource> download(
            @RequestParam String platform,
            @RequestParam String filename) throws MalformedURLException {
        Path filePath = Paths.get(props.getInstallerDir()).resolve(filename);
        Resource resource = new UrlResource(filePath.toUri());
        if (!resource.exists()) {
            return ResponseEntity.notFound().build();
        }
        return ResponseEntity.ok()
                .contentType(MediaType.APPLICATION_OCTET_STREAM)
                .header(HttpHeaders.CONTENT_DISPOSITION, "attachment; filename=\"" + filename + "\"")
                .body(resource);
    }
}

