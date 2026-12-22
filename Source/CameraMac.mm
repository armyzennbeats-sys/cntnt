// macOS: a plug-in may only touch the camera if its host app declares NSCameraUsageDescription;
// otherwise macOS ends the host. Check before opening anything.
#include <juce_core/juce_core.h>
#if JUCE_MAC
#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
namespace cntnt
{
bool macHostMayUseCamera()
{
    id desc = [[NSBundle mainBundle] objectForInfoDictionaryKey: @"NSCameraUsageDescription"];
    if (desc == nil) return false;
    if (@available (macOS 10.14, *))
    {
        const auto st = [AVCaptureDevice authorizationStatusForMediaType: AVMediaTypeVideo];
        if (st == AVAuthorizationStatusDenied || st == AVAuthorizationStatusRestricted) return false;
        if (st == AVAuthorizationStatusNotDetermined)
            [AVCaptureDevice requestAccessForMediaType: AVMediaTypeVideo completionHandler: ^(BOOL) {}];
    }
    return true;
}
}
#endif
