const std = @import("std");
export fn check_digest(data: [*]const u8, len: usize, expected: [*]const u8) c_int {
    var hash: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(data[0..len], &hash, .{});
    const hex = std.fmt.bytesToHex(hash, .lower);
    return @intFromBool(std.mem.eql(u8, &hex, expected[0..64]));
}
