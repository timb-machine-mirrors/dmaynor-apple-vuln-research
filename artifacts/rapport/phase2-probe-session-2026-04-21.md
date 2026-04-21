# Phase 2 probe session — 2026-04-21 14:3x..14:5x EDT

## Probe 1: empty connection
```
socket.connect(127.0.0.1:49152) → OK
recv(16) → 01 00 00 00  (4 bytes)
close
```

## Probe 2: send single 0x00
```
greet = 01 00 00 00
send(\x00)  # 1 byte
recv → 01 00 00 00  (rapportd sent a second greeting)
```

## Probe 3: send 4-byte-LE-len=16 + 16 zeros
```
greet = 01 00 00 00
send(10 00 00 00 + 16 zeros) = 20 bytes
rapportd log:
  Server state: CInit -> SAccept
  Server state: SAccept -> SPairWait
  ### Ignoring unhandled frame 0x10 (SessionStartRequest), 0 bytes
  ### Ignoring unhandled frame 0x00 (Invalid), 0 bytes  x4
```
CONCLUSION: 3-byte header [type u8][length u16 BE]; frame 0x10 = SessionStartRequest

## Probe 4: enum 0x00..0x40 in separate connections
Most connections torn down before frame dispatched due to immediate close().
Only 0x00 seen with count of "1 bytes" length — suggests different read-buffer
interaction when only 3 bytes sent per connection.

## Passive capture (not my probes): iPhone peer performing real PairVerify M1
```
CUPairingSession: Activate: sessionType=PairVerifyServer, flags=[HomeKit]
PairVerify server M1 -- start request
    0x06 (State),       1 bytes, 01
    0x03 (Public Key),  32 bytes [ephemeral X25519 pub key]
    0x19 (AppFlags),    1 bytes, 01
PairVerify server M2 -- start response
    0x05 (EncryptedData), 85 bytes
```
Confirms HAP TLV8 over CLinkCnx frame transport.
