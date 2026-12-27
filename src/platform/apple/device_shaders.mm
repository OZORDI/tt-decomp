/**
 * device_shaders.mm — compiles the game's shaders on the device and keeps them
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Metal compiles a text at any time, but takes a second or more for each shader, which would be
 * seen in a match. So the installer does it once. The result is written with serializeToURL:, which every MTLLibrary has but
 * no header names. Where it is missing or fails, the text is kept instead: the system remembers what it has compiled, so that
 * the next time takes no longer than reading a file.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/device_shaders.hpp"

#include "platform/apple/app_files.hpp"
#include "platform/apple/metal_objects.hpp"

#include <cstdio>

#include <unistd.h>

@protocol WritableLibrary
- (BOOL)serializeToURL:(NSURL*)url error:(NSError**)pError;
@end

namespace {

NSString* GetPath(const std::string& name, const std::string& folder, const char* pEnding) {
    return @((folder + "/" + name + pEnding).c_str());
}

bool Exists(NSString* path) {
    return access(path.fileSystemRepresentation, R_OK) == 0;
}

/** The same choices as FLAGS in tools/assets/shader_library.py. */
MTLCompileOptions* GetOptions() {
    MTLCompileOptions* const options = [MTLCompileOptions new];
    options.preprocessorMacros = @{@"__air__": @1};
    options.preserveInvariance = YES;       // without it hair, drawn several times over itself, gets holes
    if (@available(macOS 15.0, iOS 18.0, *)) {
        options.mathMode = MTLMathModeRelaxed;
    }
    return options;
}

std::string Describe(NSError* error) {
    return error != nil ? error.localizedDescription.UTF8String : "no reason is known";
}

bool Rename(NSString* from, NSString* to) {
    return std::rename(from.fileSystemRepresentation, to.fileSystemRepresentation) == 0;
}

}  // namespace

std::string deviceShaders_GetFolder() {
#if TT_PLATFORM_IOS
    const char* const pPlatform = "ios";
#else
    const char* const pPlatform = "macos";
#endif
    return std::string(appFiles_GetConvertedFolder()) + "/../shaders/" + pPlatform + "-v" + std::to_string(kShaderVersion);
}

std::string deviceShaders_Compile(const std::string& name, const std::string& text, const std::string& folder) {
    @autoreleasepool {
        id<MTLDevice> const device = metal::GetDevice();
        NSString* const source = [[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSUTF8StringEncoding];
        NSError* error = nil;
        id<MTLLibrary> library = source != nil ? [device newLibraryWithSource:source options:GetOptions() error:&error] : nil;
        if (library == nil) {
            return Describe(error);
        }
        NSString* const unfinished = GetPath(name, folder, ".new");
        [NSFileManager.defaultManager removeItemAtPath:unfinished error:nil];
        if ([library respondsToSelector:@selector(serializeToURL:error:)]) {
            NSURL* const url = [NSURL fileURLWithPath:unfinished];
            error = nil;
            if ([(id<WritableLibrary>)library serializeToURL:url error:&error]
                && [[device newLibraryWithURL:url error:&error].functionNames containsObject:@(name.c_str())]) {
                return Rename(unfinished, GetPath(name, folder, ".metallib")) ? "" : "it cannot be written";
            }
        }
        error = nil;
        if (![source writeToFile:unfinished atomically:NO encoding:NSUTF8StringEncoding error:&error]) {
            return Describe(error);
        }
        return Rename(unfinished, GetPath(name, folder, ".metal")) ? "" : "it cannot be written";
    }
}

bool deviceShaders_Has(const std::string& name, const std::string& folder) {
    return Exists(GetPath(name, folder, ".metallib")) || Exists(GetPath(name, folder, ".metal"));
}

void deviceShaders_SetComplete(const std::string& folder) {
    [NSData.data writeToFile:GetPath("complete", folder, "") atomically:YES];
}

bool deviceShaders_IsComplete(const std::string& folder) {
    return Exists(GetPath("complete", folder, ""));
}

id<MTLLibrary> deviceShaders_Load(const std::string& name, const std::string& folder) {
    id<MTLDevice> const device = metal::GetDevice();
    NSError* error = nil;
    if (NSString* const path = GetPath(name, folder, ".metallib"); Exists(path)) {
        if (id<MTLLibrary> const library = [device newLibraryWithURL:[NSURL fileURLWithPath:path] error:&error]) {
            return library;
        }
    }
    NSString* const source = [NSString stringWithContentsOfFile:GetPath(name, folder, ".metal") encoding:NSUTF8StringEncoding error:nil];
    return source != nil ? [device newLibraryWithSource:source options:GetOptions() error:&error] : nil;
}

#endif  // TT_PLATFORM_APPLE
