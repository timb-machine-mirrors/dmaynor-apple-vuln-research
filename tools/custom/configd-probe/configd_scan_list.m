#import <Foundation/Foundation.h>
#import <SystemConfiguration/SystemConfiguration.h>
#import <CoreWLAN/CoreWLAN.h>

int main(void) {
    @autoreleasepool {
        // Try CoreWLAN API for scan results
        printf("=== CoreWLAN WiFi Scan Cache ===\n\n");
        
        CWWiFiClient *client = [CWWiFiClient sharedWiFiClient];
        CWInterface *iface = client.interface;
        
        if (iface) {
            printf("Interface: %s\n", iface.interfaceName.UTF8String);
            printf("SSID: %s\n", iface.ssid.UTF8String ?: "(null)");
            printf("BSSID: %s\n", iface.bssid.UTF8String ?: "(null)");
            printf("Channel: %ld\n", (long)iface.wlanChannel.channelNumber);
            printf("RSSI: %ld\n", (long)iface.rssiValue);
            printf("Noise: %ld\n", (long)iface.noiseMeasurement);
            
            // Try to get cached scan results (no active scan needed)
            NSError *err = nil;
            NSSet<CWNetwork *> *networks = [iface cachedScanResults];
            if (networks) {
                printf("\nCached scan results: %lu networks\n\n", (unsigned long)networks.count);
                int idx = 0;
                for (CWNetwork *net in networks) {
                    printf("  [%d] SSID=\"%s\" BSSID=%s CH=%ld RSSI=%ld NOISE=%ld %s\n",
                           idx++,
                           net.ssid.UTF8String ?: "(hidden)",
                           net.bssid.UTF8String ?: "(null)",
                           (long)net.wlanChannel.channelNumber,
                           (long)net.rssiValue,
                           (long)net.noiseMeasurement,
                           net.ibss ? "IBSS" : "");
                    if (idx >= 50) { printf("  ... more\n"); break; }
                }
            } else {
                printf("No cached scan results\n");
            }
        } else {
            printf("No WiFi interface\n");
        }
    }
    return 0;
}
