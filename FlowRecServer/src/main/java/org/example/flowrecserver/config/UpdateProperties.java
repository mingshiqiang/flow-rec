package org.example.flowrecserver.config;

import org.springframework.boot.context.properties.ConfigurationProperties;

@ConfigurationProperties(prefix = "update")
public class UpdateProperties {

    private String downloadBaseUrl;

    // Absolute path to the directory containing installer files and version.json
    private String installerDir;

    public String getDownloadBaseUrl() {
        return downloadBaseUrl;
    }

    public void setDownloadBaseUrl(String downloadBaseUrl) {
        this.downloadBaseUrl = downloadBaseUrl;
    }

    public String getInstallerDir() {
        return installerDir;
    }

    public void setInstallerDir(String installerDir) {
        this.installerDir = installerDir;
    }
}
