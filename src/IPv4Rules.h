#import <arpa/inet.h>

// Persist numeric targets separately from hostnames. Only RFC 1918 networks
// may bypass the per-address public routing filters.
static BOOL privateIPv4(uint32_t n) {
    return (n>>24)==10 || (n>>20)==0xac1 || (n>>16)==0xc0a8;
}

static NSString *ipRule(NSString *input) {
    if(!input.length || input.length>18)return nil;
    NSArray *parts=[input componentsSeparatedByString:@"/"];
    NSString *address=parts[0];
    NSUInteger bits=32;
    if(parts.count==2) {
        bits=[parts[1] integerValue];
        if(bits<8 || bits>32 || ![parts[1] isEqual:@(bits).stringValue])return nil;
    } else if(parts.count!=1)return nil;
    else if([address hasSuffix:@".*"]) {
        while([address hasSuffix:@".*"] && bits>8) {
            bits-=8;
            address=[address substringToIndex:address.length-2];
        }
        for(NSUInteger i=bits;i<32;i+=8)address=[address stringByAppendingString:@".0"];
    }
    struct in_addr addr;
    if(inet_pton(AF_INET,address.UTF8String,&addr)!=1 || ![address isEqual:@(inet_ntoa(addr))])return nil;
    uint32_t n=ntohl(addr.s_addr);
    if(bits<32) {
        NSUInteger minimum=(n>>24)==10?8:(n>>20)==0xac1?12:16;
        if(!privateIPv4(n) || bits<minimum || (n & (UINT32_MAX>>bits)))return nil;
        return [NSString stringWithFormat:@"%@/%lu",address,(unsigned long)bits];
    }
    // Mirror the non-unicast, loopback, link-local and virtual exclusions.
    const uint8_t *octet=(const uint8_t *)&addr.s_addr;
    if(!octet[0] || octet[0]>=224 || octet[0]==127 ||
       (octet[0]==169 && octet[1]==254) || (octet[0]==100 && octet[1]>=64 && octet[1]<=127) ||
       (octet[0]==198 && (octet[1]==18 || octet[1]==19)) ||
       (octet[0]==192 && octet[1]==0 && (octet[2]==0 || octet[2]==2)))return nil;
    return address;
}

static NSString *displayIP(NSString *rule) {
    NSArray *fields=[rule componentsSeparatedByString:@"/"];
    if(fields.count!=2 || [fields[1] integerValue]%8)return rule;
    NSMutableArray *octets=[[fields[0] componentsSeparatedByString:@"."] mutableCopy];
    for(NSUInteger i=[fields[1] integerValue]/8;i<4;i++)octets[i]=@"*";
    return [octets componentsJoinedByString:@"."];
}

static BOOL hasPrivateTarget(NSArray *items) {
    for(NSString *item in items) {
        NSString *ip=ipRule(item);
        if(ip && ([ip containsString:@"/"] || privateIPv4(ntohl(inet_addr(ip.UTF8String)))))return YES;
    }
    return NO;
}

// Arguments are validated, canonical numeric targets.
static BOOL ipContains(NSString *network, NSString *target) {
    if(!network || !target)return NO;
    NSArray *a=[network componentsSeparatedByString:@"/"], *b=[target componentsSeparatedByString:@"/"];
    if(a.count==1)return [network isEqual:target];
    NSUInteger bits=[a[1] integerValue];
    if(b.count==2 && [b[1] unsignedIntegerValue]<bits)return NO;
    uint32_t diff=ntohl(inet_addr([a[0] UTF8String]) ^ inet_addr([b[0] UTF8String]));
    return !(diff>>(32-bits));
}
