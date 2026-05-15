package org.example.flowrecserver.dto;

public class UpdateCheckResponse {

    private String latestVersion;
    private boolean updateAvailable;
    private String downloadUrl;
    private String filename;
    private String releaseNotes;
    private boolean mandatory;

    public UpdateCheckResponse() {
    }

    public UpdateCheckResponse(String latestVersion, boolean updateAvailable,
                                String downloadUrl, String filename,
                                String releaseNotes, boolean mandatory) {
        this.latestVersion = latestVersion;
        this.updateAvailable = updateAvailable;
        this.downloadUrl = downloadUrl;
        this.filename = filename;
        this.releaseNotes = releaseNotes;
        this.mandatory = mandatory;
    }

    public String getLatestVersion() {
        return latestVersion;
    }

    public void setLatestVersion(String latestVersion) {
        this.latestVersion = latestVersion;
    }

    public boolean isUpdateAvailable() {
        return updateAvailable;
    }

    public void setUpdateAvailable(boolean updateAvailable) {
        this.updateAvailable = updateAvailable;
    }

    public String getDownloadUrl() {
        return downloadUrl;
    }

    public void setDownloadUrl(String downloadUrl) {
        this.downloadUrl = downloadUrl;
    }

    public String getFilename() {
        return filename;
    }

    public void setFilename(String filename) {
        this.filename = filename;
    }

    public String getReleaseNotes() {
        return releaseNotes;
    }

    public void setReleaseNotes(String releaseNotes) {
        this.releaseNotes = releaseNotes;
    }

    public boolean isMandatory() {
        return mandatory;
    }

    public void setMandatory(boolean mandatory) {
        this.mandatory = mandatory;
    }
}
