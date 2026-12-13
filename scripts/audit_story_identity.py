"""Read-only pinned EXE evidence; does not establish live story identity."""
import argparse
import hashlib
import json
from pathlib import Path
import struct

from audit_game import PE, PEError

EXPECTED = '16c79a3be483e582719e43d7b451e887e89414be81ca7ecfc0536dd8185e6c2f'


def audit(path):
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != EXPECTED:
        raise ValueError('Unknown executable; story interpretation refused')
    pe = PE(data)

    def read(at, size):
        section = pe.section_at_va(at)
        if not section:
            raise PEError('Unmapped story evidence')
        offset = at - pe.base - section['rva']
        if offset < 0 or size > section['raw_size'] - offset:
            raise PEError('Story evidence outside section raw data')
        return pe.take(section['raw_offset'] + offset, size)

    def match(at, expected):
        if read(at, len(expected)) != expected:
            raise ValueError(f'Story evidence mismatch at {at:08x}')

    # All comparisons use the same string comparator; successful branches
    # store a fixed enum, never a dynamic chapter number. ESI=input, EDI=out.
    modes = (
        (0x44cf40, 0x18f4f44, 'PLAYING_CHAPTER', 0x44cf52, 0),
        (0x44cf57, 0x18f4f38, 'MAIN_MENU', 0x44cf69, 1),
        (0x44cf72, 0x18f4f2c, 'IDLE_GAME', 0x44cf84, 2),
        (0x44cf8d, 0x18f4f20, 'PAUSED_GAME', 0x44cf9f, 3),
        (0x44cfa8, 0x18f4f18, 'PLAYING', 0x44cfba, 4),
        (0x44cfc3, 0x18f4f00, 'BROWSING_FAMILY_ALBUM', 0x44cfd5, 5),
        (0x44cfde, 0x18f4ef4, 'END_LIST', 0x44cff0, 7),
    )
    for start, string, name, store, value in modes:
        match(string, name.encode('ascii') + b'\0')
        call = start + 6
        match(start, b'\x68' + struct.pack('<I', string) + b'\x56\xe8'
              + struct.pack('<i', 0xe73b3b - (call + 5)))
        # cmp result is zero on the first equality; the remaining branches
        # write explicit immediate enum values.
        if value == 0:
            match(start + 11, bytes.fromhex('83c40885c07505'))
            match(store, bytes.fromhex('8907b001c3'))
        else:
            match(start + 11, bytes.fromhex('83c40885c07509'))
            match(store, b'\xc7\x07' + struct.pack('<I', value)
                  + bytes.fromhex('b001c3'))
    match(0x44cff9, bytes.fromhex('32c0c3'))
    match(0x454005, bytes.fromhex('e8368fffff'))
    match(0x454013, bytes.fromhex('8b0d34c4bd016a006a0150e8cdd84101'))

    # The returned object is main+4: interface+0x68 is main+0x6c.
    match(0xb2d230, bytes.fromhex('b85c39cc01c3'))
    match(0xb2c690, bytes.fromhex('8b4168c3'))
    match(0xb4058f, bytes.fromhex('b95c39cc01e8f7c0feff508b47108bcaffd0'))
    # A different field is zeroed relative to the main object's this.
    # This is NOT evidence that the candidate above is cleared on unload.
    match(0xb2c9d0, bytes.fromhex('8b44240433d28941143bc27518895168'))
    match(0xb2cc30, bytes.fromhex('6a00b95839cc01e894fdffff'))
    match(0xb2c220, bytes.fromhex('8b44240489416cc20400'))

    # Derived save interface slot +0x30 is the asynchronous load wrapper.
    # Its second argument is stored at interface+0x64 (main+0x68), while
    # the requested save ID is stored in the allocated operation at +8.
    match(0xb666a6, bytes.fromhex('c7460468469701'))
    match(0x1974668 + 0x30, struct.pack('<I', 0xb2d020))
    match(0x450ca3, bytes.fromhex('8b10578bc88b423056ffd0'))
    match(0xb2d020, bytes.fromhex('8b442408568b7424085750568bf9e80df7ffff'))
    match(0xb2d033, bytes.fromhex('6a0ce8f6478dff83c40485c0741b'))
    match(0xb2d057, bytes.fromhex('5f5ec2080033c0508d4ffce859f9ffff5f5ec20800'))
    match(0xb2c740, bytes.fromhex('8b442408894164c7411808000000c6412100c20800'))
    match(0xb2d041, bytes.fromhex('508d4ffcc7003c349701c6400400897008e869f9ffff'))
    match(0xb2c9c0, bytes.fromhex('8b442404894114894110c20400'))

    # Native Continue selects a catalogue record before enqueueing its request.
    # Rank +0x0c is unsigned/strictly increasing; a tie retains vector order.
    # Do not label the rank a timestamp or treat the selection as loaded state.
    match(0x11c3690, bytes.fromhex(
        '83ec08558b690c8b491033d233c089542404894c24083be974545356578b7c241c'
        '8b75008b5e0885ff74338bcf69c9d00700008d57ff69d2d00700004983ff017503'
        '8d57633bdf74083bda72113bd9770d8b4e0c3bc173068bc18974241083c5043b6c'
        '241475ba8b4424105f5e5b5d83c408c20400'))
    match(0x473cbb, bytes.fromhex(
        '8b5424108b0d500cac015652e8c4f9d4008bf085f674318b86c80000008b0d580cac01'
        '5750e82bfbd4008b7e088bcee80192d400506a01578bcbe836cffdff5f5e5b83c408'
        'c204005e32c05b83c408c20400'))
    match(0x450c44, bytes.fromhex('8b4424148986c00000008b74240c83fe64'))
    match(0x450c80, bytes.fromhex(
        '8b44241083e800741083e801740433ffeb0cbf02000000eb05bf01000000e88dc56d00'
        '8b10578bc88b423056ffd05fb0015ec20c00'))

    # Follow the queued load operation, including failure/replacement paths.
    # The owner ignores its AL result and dispatches replacement operations;
    # neither AL nor operation disappearance is a completed-world signal.
    match(0x197343c + 4, struct.pack('<I', 0xb40570))
    match(0xb6a7b7, bytes.fromhex('8b4e108b118b4204ffd08b4e10394e140f8441010000'))
    match(0xb6a7d9, bytes.fromhex('8b4e14894e103bcb75d4'))
    match(0xb406d1, bytes.fromhex('8b0d500cac018b018b56088b401452ffd085c00f85c3000000'))
    match(0xb406ea, bytes.fromhex('8b0d480cac018b118b46088b521050ffd284c0747e'))
    # A nonzero SAVE reader result can still enqueue the SAVE writer operation.
    match(0xb40709, bytes.fromhex('8b460850e87ebf67008bc8e867be670083f8010f8526ffffff'))
    match(0xb4074d, bytes.fromhex('c70744349701c6470400894708c7470c00000000e86ac2feff'))
    # A zero reader result instead schedules 0x1973464. Both this path and the
    # other error/allocation-refusal paths return AL=1 after replacing pending.
    match(0xb4077d, bytes.fromhex('6a0ce8ac108cff83c40485c07450'))
    match(0xb4079a, bytes.fromhex('c70064349701885004e828c2feff5fb0015ec3'))
    match(0xb407ad, bytes.fromhex('6a20e87c108cff83c40485c07420'))
    match(0xb407c6, bytes.fromhex('e855eaffff50b95839cc01e8fac1feff5fb0015ec3'))
    match(0xb407db, bytes.fromhex('33c050b95839cc01e8e8c1feff5fb0015ec3'))
    match(0x1973464 + 4, struct.pack('<I', 0xb3fcb0))
    match(0xb3fcb3, bytes.fromhex('e8580466008b108bc88b82a8000000ffd085c0742d'))
    match(0xb3fce1, bytes.fromhex('e85af8ffff50b95839cc01e8dfccfeff32c05ec3'))
    match(0xb3fd05, bytes.fromhex('e8b6f9ffff50b95839cc01e8bbccfeff32c05ec3'))
    match(0xb3fd19, bytes.fromhex('33c050b95839cc01e8aaccfeff32c05ec3'))
    # Resolve the two follow-up constructors and their completion callbacks.
    # The callback argument selects another operation even on its false path.
    match(0xb3f586, bytes.fromhex('c70684409701c7460478409701894e1c'))
    match(0xb3f6fb, bytes.fromhex('c706bc409701c74604b0409701'))
    match(0x1974084 + 8, struct.pack('<I', 0xb2cc70))
    match(0x19740bc + 8, struct.pack('<I', 0xb2cdb0))
    for table, callback_table in ((0x1974084, 0x1974078), (0x19740bc, 0x19740b0)):
        match(table + 4, struct.pack('<I', 0xb3e850))
        match(table + 0x0c, struct.pack('<I', 0xb3e840))
        match(callback_table, struct.pack('<I', 0xb3e8e0))
    # Shared update dispatches slot+8(1) at state0, and slot+8(0) at state2.
    # That argument is a lifecycle phase, not a successful-load boolean.
    match(0xb3e853, bytes.fromhex('8b461483e800746483e801743283e801756a'))
    match(0xb3e875, bytes.fromhex('8b168b42086a008bcec7461000000000ffd0c7461403000000b0015ec3'))
    match(0xb3e892, bytes.fromhex('8b168b420cffd084c07532'))
    match(0xb3e8ad, bytes.fromhex('c7461000000000c7461403000000b0015ec3'))
    match(0xb3e8bf, bytes.fromhex('8b068b50086a01ffd2c7461401000000b0015ec3'))
    match(0xb3e840, bytes.fromhex('b001c3'))
    # Service callback this is main+4: its second argument goes to main+0x0c,
    # then main+0x14 becomes state2. It never inspects the first argument.
    match(0xb3e8e0, bytes.fromhex('8b442408894108c7411002000000b001c20800'))
    # The service is reached through the installed menu singleton, not a
    # checkpoint getter. SDK C_Menu names corroborate this exact native route;
    # they do not establish an ABI safe to call from the mod.
    match(0xb3f55e, bytes.fromhex('e8bddd90ff'))
    match(0xb3f565, bytes.fromhex('e8b6e190ff'))
    match(0x44d720, bytes.fromhex('e92b4b4100'))
    match(0x862250, bytes.fromhex('a128accb01c3'))
    match(0x901054, bytes.fromhex('e897c3ffff33d285c00f95c2a328accb01'))
    match(0x8fd41f, bytes.fromhex('c70764169601'))
    match(0x1961664 + 8, struct.pack('<I', 0x845220))
    match(0x1961664 + 4, struct.pack('<I', 0x904120))
    match(0x845235, bytes.fromhex('8b018b4004'))
    match(0x845258, bytes.fromhex('6a0068e8a9cb01ffd0c22400'))
    match(0x90423a, bytes.fromhex('568bcde85e95ffff'))
    match(0x8fd7e7, bytes.fromhex('6a028d56405283c008508bcfe868bffdff'))
    match(0xb2cc70, bytes.fromhex('807c240400568bf1746b'))
    match(0xb2ccf3, bytes.fromhex('c7005c3497015e89442404b95839cc01e9c8fcffff'))
    match(0xb2cdb0, bytes.fromhex('807c240400568bf17445'))
    match(0xb2ce0d, bytes.fromhex('c7005c3497015e89442404b95839cc01e9aefbffff'))
    match(0x197345c + 4, struct.pack('<I', 0xb2cc30))
    match(0xb2cc55, bytes.fromhex('6a00b95c39cc01e8fffaffff32c0c3'))

    # Lua SaveGame resolves an asynchronous request ticket and then an object.
    # The ticket is generated separately from the Lua numeric argument.
    match(0x196e1f0, b'SaveGame\0')
    match(0x1aaa368, struct.pack('<II', 0x196e1f0, 0xad6620))
    match(0xad6633, bytes.fromhex('8d44241c506a0257e8f09d96ff'))
    match(0xad6648, bytes.fromhex('e8e36b05008bf08b168b4424108b5234508bceffd2'))
    match(0xad665d, bytes.fromhex('8b168b5238508d442410508bceffd2'))
    match(0x1974668 + 0x34, struct.pack('<I', 0xb6e130))
    match(0x1974668 + 0x38, struct.pack('<I', 0xb4efc0))
    match(0xb6e136, bytes.fromhex('f6461c01740933c05e83c40cc20400'))
    match(0xb6e158, bytes.fromhex('a1a0baaa018944240c40a3a0baaa01'))
    match(0xb6e167, bytes.fromhex('8b44241c8d4c241c5189442414'))
    match(0xb6e193, bytes.fromhex('8d54240c8d7e50528bcfe89eedffff'))
    match(0xb6cf84, bytes.fromhex('8b4424108b08890e8b500483c008508d4e08895604'))
    match(0xb4efd0, bytes.fromhex('39107506837808007540'))
    match(0xb6e20d, bytes.fromhex('8b44240c5f5b5e83c40cc20400'))

    # Main-object update consumes operations before dispatching state 9.
    # Queue notification is not itself a disk-write success result.
    match(0x19746b8 + 0x0c, struct.pack('<I', 0xb6a6d0))
    match(0x19746b8 + 0x18, struct.pack('<I', 0xb2d070))
    match(0xb2d090, bytes.fromhex('c70044349701895008e822f9ffff'))
    match(0xb6a7b7, bytes.fromhex('8b4e108b118b4204ffd08b4e10394e14'))
    match(0xb6a7e3, bytes.fromhex('8b461c4883f8080f871b010000ff248518a9b600'))
    match(0xb6a918 + 8 * 4, struct.pack('<I', 0xb6a8bd))
    match(0xb6a8bd, bytes.fromhex('8b7e588b4f0855e8b7cd6700'))
    match(0xb6a8c9, bytes.fromhex('8b4e0c0fb656188b018b401c52ffd0'))
    match(0xb6a8dd, bytes.fromhex('8d6e54518bcde8f844ffff8bcde87198fcff'))
    match(0xb6a8f4, bytes.fromhex('8b46588b48048b168b5218518bceffd2'))
    match(0x11e2228, bytes.fromhex('c6400801894010'))
    match(0x11e7687, bytes.fromhex('8bf9806708fee8fefeffff'))

    # Concrete backend writer, reached after SAVE serialization. Its zero
    # result is checked by the operation but is not proven durable storage.
    match(0x11cb783, bytes.fromhex('c700b4c69001a3500cac01'))
    match(0x190c6b4 + 0x10, struct.pack('<I', 0x11ca700))
    match(0xb40932, bytes.fromhex('8b0d500cac018b018b56088b401068e840970152ffd085c00f8575ffffff'))
    match(0x190c68c, b'%s/%s.dat\0')
    match(0x11ca760, bytes.fromhex('5fb8feffffff5d81c40c040000c20800'))
    match(0x11ca811, bytes.fromhex('8bcdffd28bf03bf37529'))
    match(0x11ca86a, bytes.fromhex('8bceffd08b4f048954241c8b118bd88b4238ffd033c93bd87506394c241c7415'))
    match(0x11ca8b2, bytes.fromhex('ffd28b4c241433db3bc1751f3bd3751b'))
    match(0x11ca8d2, bytes.fromhex('ffd283f804750485d27435'))
    match(0x11ca905, bytes.fromhex('83c8ff5d81c40c040000c20800'))
    match(0x11ca912, bytes.fromhex('8b55008b82b4000000568bcdffd0'))
    match(0x11ca9a6, bytes.fromhex('8b55008b421c8bcdffd05e5b5f33c05d81c40c040000c20800'))

    # File read/preflight uses the same shared stream as the SAVE service.
    # Pin the footer read/count checks and signed-byte DJB2 checksum route.
    match(0x190c6b4 + 0x14, struct.pack('<I', 0x11c3340))
    match(0x11c3340, bytes.fromhex('81ec08030000'))
    match(0x11bf960, bytes.fromhex('a1440cac0183c020894104c3'))
    match(0x11ca2ee, bytes.fromhex('8b0d440cac0183c120894e04'))
    match(0x11c3419, bytes.fromhex('83f8040f851901000085d20f8511010000'))
    match(0x11c3443, bytes.fromhex('e8d8e4ffff84c07424'))
    match(0x11c3499, bytes.fromhex('6a0083ef04ffd2'))
    match(0x11c34a5, bytes.fromhex('8b400c8d14fd0000000052ffd084c07439'))
    match(0x11c34d3, bytes.fromhex('993bc875633bea755f'))
    match(0x11c356e, bytes.fromhex('e8cd2f6b008bc8e866ea6a005584c07527'))
    match(0x11c35be, bytes.fromhex('33c05b81c408030000c20400'))
    match(0x1871fe0, bytes.fromhex('8b54240833c0b90515000085d2761e'))
    match(0x1871ff6, bytes.fromhex('0fbe3c308bd9c1e30503d903fb408bcf3bc272ec'))
    match(0x187200d, bytes.fromhex('8b54240c33c085d27409837c24100475028b023bc80f94c0c21400'))
    match(0x11bfd7d, bytes.fromhex('6a208bceffd289073d475341567407'))
    match(0x11bfdaf, bytes.fromhex('88443b104383fb2072eb'))
    match(0x11bfdbe, bytes.fromhex('6a208bceffd2894708'))
    # +0x10 is rounded allocation capacity in bits, NOT loaded payload extent.
    match(0x1823506, bytes.fromhex('c700e0dd9201'))
    match(0x192dde0 + 0x0c, struct.pack('<I', 0x183d5f0))
    match(0x183d615, bytes.fromhex('c1e903b81f85eb51f7e1c1ea054269d220030000895610'))
    match(0x183d66c, bytes.fromhex('0146108b4610c1e80383c004'))
    match(0x192dde0 + 0x34, struct.pack('<I', 0x11bb7e0))
    match(0x192dde0 + 0x3c, struct.pack('<I', 0x11bb820))
    match(0x192dde0 + 0x40, struct.pack('<I', 0x11bb830))
    match(0x11bb7e0, bytes.fromhex('8b4108c1e00503410ca8077405c1f80340c3c1f803c3'))
    match(0x11bb820, bytes.fromhex('8b4104c3'))
    match(0x11bb830, bytes.fromhex('8b4110c3'))
    match(0x11bd1c1, bytes.fromhex('8bcee8286366008d4e20e8206366008935440cac01'))

    # Later operation writes the candidate BEFORE dispatching SAVE data work.
    # A matching candidate is not evidence that the requested load succeeded.
    match(0x1973444 + 4, struct.pack('<I', 0xb407f0))
    match(0xb407f0, bytes.fromhex('568bf18b460c83e800742d'))
    match(0xb40828, bytes.fromhex('807e0400750c8b460885c07405a3c439cc01'))
    match(0xb4083a, bytes.fromhex('803d7c39cc01007462'))
    match(0xb40843, bytes.fromhex('807e040075cf8b460885c074c8'))
    match(0xb40850, bytes.fromhex('8b0d480cac018b1168e8409701508b420cffd084c075b1'))
    match(0x19740e8, b'SAVE\0')
    # The false-result path schedules another operation; both true/false
    # branches are after the earlier candidate write. AL is not world proof.
    match(0xb40875, bytes.fromhex('8b4e080fb6560451528bc8e8ebeeffff'))
    match(0xb3f7b6, bytes.fromhex('c706d8409701c74604cc409701894e1c'))
    match(0x19740d8 + 8, struct.pack('<I', 0xb2ce40))
    match(0xb2cec1, bytes.fromhex('8b4e1c8a5618c70044349701885004894808c7400c00000000'))

    # CGame's registered Game Restore callback is a virtual forwarding thunk.
    # In this installed CGame table its destination is an empty handler. This
    # does not describe other modules' handlers or establish the context type.
    match(0x1167210, bytes.fromhex('a1bce8ab01c3'))
    match(0x5c9e8b, bytes.fromhex('e880d3b900'))
    match(0x5c9e96, bytes.fromhex('8b108b521c6a006a00518b0d14feab01d91c24'))
    match(0x5c9ea9, bytes.fromhex('68a07759005168f40100006a138bc8ffd2'))
    match(0x5977a0, bytes.fromhex('8b01ff6030'))
    match(0x5c21dd, bytes.fromhex('c70618af9001'))
    match(0x190af18 + 0x14, struct.pack('<I', 0x5cd760))
    match(0x190af18 + 0x30, struct.pack('<I', 0x58a740))
    match(0x58a740, bytes.fromhex('c20400'))

    # Resolve the actual SAVE service and its read-side layer dispatcher.
    match(0x11cb73e, bytes.fromhex('8bc8e88bf8ffffa3480cac01'))
    match(0x11cafdb, bytes.fromhex('c7060cc79001'))
    match(0x190c70c + 0x0c, struct.pack('<I', 0x11c55f0))
    match(0x190c70c + 0x10, struct.pack('<I', 0x11c59a0))
    match(0x11c59a0, bytes.fromhex('81ec840100005356578bbc24940100008bf1'))
    match(0x11c5c28, bytes.fromhex('5d5f5eb0015b81c484010000c20400'))
    match(0x190c70c + 0x10, struct.pack('<I', 0x11c59a0))
    match(0x11c5a2f, bytes.fromhex('8b44242483f819740583f8187574'))
    match(0x11c5a3d, bytes.fromhex('397c2428756e'))
    match(0x11c5b70, bytes.fromhex('8d4c2414518d542424528d4e08e82ee0ffff'))
    match(0x11c5b8f, bytes.fromhex('8b48108b511c83fa097d3983fa087517'))
    match(0x11c5bc4, bytes.fromhex('e837eaffff8ad8885c241c84db7464'))
    # A layer reader's zero result has a recovery branch. Mutable context
    # flags can promote the final BL to1 before LOAD_FAILED dispatch; final
    # AL alone does not establish that every layer restored normally.
    match(0x11c59b2, bytes.fromhex('8d5e2cc6430400c6430501'))
    match(0x11c5c37, bytes.fromhex('807e3000740c807e31007506b301885c241c'))
    match(0x11c5c49, bytes.fromhex('8b44241c8b4c241050518bcee896ecffff'))
    match(0x11c5c63, bytes.fromhex('5d5f5e8ac35b81c484010000c20400'))
    match(0x11c491a, bytes.fromhex('c6470400c6470501c744241009000000'))
    match(0x11c4938, bytes.fromhex('8b5424148d4e30518b481083c62456526a00e8b1fcffff'))
    match(0x11c468b, bytes.fromhex('8b48108b018b40048d54241052ffd0'))
    # POSTLOAD event33 is emitted inside Application's callback, before its
    # return and before the dispatcher can check/advance other callbacks. This
    # is not a transaction-wide all-layers-success barrier.
    match(0x11c5b9f, bytes.fromhex('8b5424108d4e30518b4e045752c6462000518b4810eb0e'))
    match(0x11c5bb6, bytes.fromhex('8b4424108d5630528b5604575052'))
    match(0x507d81, bytes.fromhex('8b761085f67409803e000f8514feffff'))
    match(0x507d5a, bytes.fromhex('83f8080f85f3000000'))
    match(0x507e28, bytes.fromhex('e8e3f3c5008b106a008bc88b42106a21ffd0'))
    match(0x507e3a, bytes.fromhex('8b0d580cac0180791c007426e8f5bacb00'))
    match(0x507e4b, bytes.fromhex('5f5eb0015b83c410c20400'))
    # Stream dispatcher tests callback result, then reads the next key; the
    # zero-stream vector continues and ANDs all results without short circuit.
    match(0x11c469a, bytes.fromhex('8b4c24348039008ad875078bcfe804eb650084db7426'))
    match(0x11c46b0, bytes.fromhex('8b178b42046a208bcfffd08944242c3bc675ad'))
    match(0x11c4713, bytes.fromhex('8b0e8b118b52048d44241050ffd283c60422d83b750875e8'))
    match(0x11c472b, bytes.fromhex('5f5e5d8ac35b83c414c21000'))
    # ID-indexed layer map and ascending signed-priority registration vector.
    # This is catalogue order, not the non-null stream's serialized key order.
    match(0x11c3c65, bytes.fromhex('39700c7d058b4008eb048bd08b008078150074ec'))
    match(0x11ca3a8, bytes.fromhex('3b461073538d4c2410518d542408528d4e14e89198ffff'))
    match(0x11ca3c8, bytes.fromhex('8b7010578b7c24108b4704'))
    match(0x11ca14e, bytes.fromhex('8b442410895e1889461c'))
    match(0x11ca182, bytes.fromhex('897e205f8bc65e5bc20400'))
    # Actual read-only catalogue found two registrations after Application in
    # the priority vector. Pin their thunks and the second reader's layer8 arm;
    # neither vector order nor these branches prove serialized execution order.
    match(0x18f4dc0+4, struct.pack('<I',0x471f00))
    match(0x471f00, bytes.fromhex('b93c5bab01e9d6acfdff'))
    match(0x44cbe0, bytes.fromhex('8b44240450e8d6bbc9008bc8e8cf86ce00c20400'))
    match(0x18f53a0+4, struct.pack('<I',0x4ec970))
    match(0x4ec970, bytes.fromhex('8b0d285aab01e925feffff'))
    match(0x4ec7a7, bytes.fromhex('8b4704488be983f8080f877b010000ff248548c94e00'))
    match(0x4ec948+7*4, struct.pack('<I',0x4ec8d4))
    match(0x4ec8d4, bytes.fromhex('8b451083f8ff7412c1e0040345483b454c7507c74510ffffffff'))
    match(0x4ec8ee, bytes.fromhex('c6457200c64573018b6d4c85ed7434'))
    # Priority31's POSTLOAD arm may skip a missing looked-up object, continue
    # its stream loop, then return AL1. Generic reader success is not proof
    # that every serialized target existed/restored; actual misses unobserved.
    match(0x10e87c0, bytes.fromhex('a17ce6ab01c3'))
    match(0x11353fd, bytes.fromhex('83f805740983f8080f853a010000'))
    match(0x1135497, bytes.fromhex('83f8080f859a000000558bcbe84894feff'))
    match(0x11354ed, bytes.fromhex('85f6744584db7441'))
    match(0x1135536, bytes.fromhex('8b5c2414836c2410010f85dffeffff'))
    match(0x1135545, bytes.fromhex('5f5e5db0015b81c4a8000000c20400'))

    # Two DATA registrations appeared only after loading in the actual catalogue.
    # Pin their context gates/delegates; callback+0x0c is a borrowed owner,
    # not a canonical mission instance. No new game call is authorized here.
    match(0x18f4e84+4, struct.pack('<I', 0x4d7e20))
    match(0x195ae48+4, struct.pack('<I', 0x882750))
    match(0x44cdc0, bytes.fromhex('566a1a8bf1e8e6fdd600c706844e8f01c7460c00000000'))
    match(0x44cde0, bytes.fromhex('8b44240489410cc20400'))
    # Owning constructors embed, bind and register the callback for layer5.
    # The generic callback constructor only sets hash/priority, not membership.
    match(0x4e690b, bytes.fromhex('8d7e246a1a8bcf895e18895e1c895e20e89062cd00'))
    match(0x4e6922, bytes.fromhex('c707844e8f01895f0c'))
    match(0x4e6a2c, bytes.fromhex('6a058976308b0d480cac0157e86339ce00'))
    match(0x83f150, bytes.fromhex('566a178bf1e856da9700c70648ae9501c7460c00000000'))
    match(0x83f170, bytes.fromhex('8b44240489410cc20400'))
    match(0x8d62d0, bytes.fromhex('8d6f1033f66a178bcdc7470840ae950189770ce8c8688e00'))
    match(0x8d62eb, bytes.fromhex('89750cc7450048ae9501'))
    match(0x8d63cd, bytes.fromhex('6a058987a0000000897f0c897f1c897f248b0d480cac0155e8b63f8f00'))
    match(0x4e68f5, bytes.fromhex('c706ac828f01c7460c94828f01c746108c828f01'))
    # Owning teardown calls SAVE unregister before deleting owned contents.
    # Unregister is a void conditional lookup/removal, not a success barrier;
    # its presence does not grant references or make a borrowed pointer safe.
    match(0x4d7626, bytes.fromhex('6a05c706ac828f01c7460c94828f01c746108c828f018b0d480cac018d6e2455e84521cf00'))
    match(0x4d7658, bytes.fromhex('8bcee8c17efdff'))
    match(0x4d76c6, bytes.fromhex('c7450070238f018b4618'))
    match(0x891705, bytes.fromhex('8b0d480cac018d46106a0550e87a809300'))
    match(0x891716, bytes.fromhex('8b46482b464433dbc1f80233ff85c07620'))
    match(0x891727, bytes.fromhex('8b4e448b0cb93bcb74088b118b026a01ffd0'))
    match(0x11c9798, bytes.fromhex('3b4610734c'))
    match(0x11c97af, bytes.fromhex('8b4424043b46187431'))
    match(0x11c97db, bytes.fromhex('3b46147408578bcee8f8feffff5f5e59c20800'))
    match(0x11c9723, bytes.fromhex('834608fc8b51048d44240c508d4e1089542410e875faffff'))
    match(0x4d7e20, bytes.fromhex('56578bf98b4c240c837904058b31b001751d'))
    match(0x4d7e32, bytes.fromhex('538bcee876b334018b4f0c56e8adffffff'))
    match(0x4d7e43, bytes.fromhex('8bce8ad8e864b334018ac35b5f5ec20400'))
    # Reader26 rejects a leading eight-bit value other than1. Once accepted,
    # the inner reader can discard an unresolved entry and still return AL1.
    match(0x4d7df0, bytes.fromhex('568b7424088b068b5004578bf96a088bceffd283e80174075f32c05ec20400'))
    match(0x4d7e0f, bytes.fromhex('568bcfe809fbffff5f5ec20400'))
    match(0x4d7940, bytes.fromhex('6a208bceffd28bf885ff0f8e4f030000'))
    match(0x4d7982, bytes.fromhex('8b068b50046a208bcec644241701ffd2'))
    match(0x4d79dd, bytes.fromhex('8b168b42048b2d20feab016a208bceffd08b5500508b421c8bcdffd0890785c0750688442413eb65'))
    match(0x4d7da7, bytes.fromhex('807c2413000f84bdfeffff'))
    match(0x4d7c6f, bytes.fromhex('8b6f5c85ed74108bcde8132d3c0055e86d9df2ff83c40457e8649df2ff83c404'))
    match(0x4d7c8f, bytes.fromhex('836c2420018b5c24140f85e4fcffff5d'))
    match(0x4d7c9f, bytes.fromhex('8b068b50046a208bceffd289434c'))
    match(0x4d7ccd, bytes.fromhex('e8de0dfaff5f5eb0015b81c4c8000000c20400'))
    # Reader23 stores a serialized word, then dispatches each existing child.
    # Empty vectors succeed; a false child result aborts without rollback here.
    match(0x882750, bytes.fromhex('8b542404837a0405568b32b00175098b490c56e8c8feffff5ec20400'))
    match(0x882630, bytes.fromhex('5356578b7c24108b078b50048bd96a208bcfffd28bcf8983b4000000'))
    match(0x882651, bytes.fromhex('8b73443b73487424'))
    match(0x882660, bytes.fromhex('8b0e8b018b502057ffd284c07417'))
    match(0x88266e, bytes.fromhex('8bcfe83b0bfa0083c6043b734875e3'))
    match(0x88267d, bytes.fromhex('5f5eb0015bc204005f5e32c05bc20400'))
    # The same opaque word is written back as32 bits, followed by existing
    # child writer calls. No checkpoint/counter/seed meaning is assigned.
    match(0x195ae48, struct.pack('<I', 0x882730))
    match(0x882730, bytes.fromhex('8b542404837a0405568b32b00175098b490c56e888feffff5ec20400'))
    match(0x8825dd, bytes.fromhex('8b8bb40000006a20518bcfffd2'))
    match(0x882600, bytes.fromhex('8b0e8b018b501c57ffd284c07417'))
    match(0x8d630d, bytes.fromhex('89474489474889474c'))
    match(0x8d6328, bytes.fromhex('8987b4000000'))
    # Actual bounded child catalogue:18 tables, eight distinct read targets.
    # Eleven tables use a no-op AL1 reader. This may be intentional for those
    # child types; registration/count/success is not restored-world evidence.
    child_readers = (
        (0x195cd28, 0x892c30), (0x195d104, 0x893590), (0x195ccc0, 0x88bbc0),
        (0x195ce94, 0x841170), (0x195cefc, 0x841170), (0x195cec8, 0x841170),
        (0x195cd90, 0x841170), (0x195cdf8, 0x88bcf0), (0x195cd5c, 0x841170),
        (0x195ccf4, 0x841170), (0x195ce2c, 0x893600), (0x195cdc4, 0x841170),
        (0x195ce60, 0x841170), (0x195c9a4, 0x88c140), (0x195d2d4, 0x841170),
        (0x195c9e0, 0x861e60), (0x195c578, 0x841170), (0x195cf3c, 0x841170))
    for table, reader in child_readers:
        match(table+0x20, struct.pack('<I', reader))
    match(0x841170, bytes.fromhex('b001c20400'))
    match(0x892c3d, bytes.fromhex('6a01ffd285c00f95c33a5e747412'))
    match(0x892c4b, bytes.fromhex('8b46300fb68856010000518bcee893fdffff'))
    match(0x892c5d, bytes.fromhex('885e745eb0015bc20400'))
    # Non-stub child contracts. These are raw stream widths/stores/delegates,
    # never identified quest IDs or permission to execute the readers.
    match(0x89359c, bytes.fromhex('6a01ffd285c00f95c00fb6c8518bcee860ffffffb0015ec20400'))
    match(0x89360c, bytes.fromhex('6a01ffd285c00f95c00fb6c8518bcee8b0ffffffb0015ec20400'))
    # The second delegate never reads its stack argument: the consumed bit
    # does not choose the branch or the constant1 passed to its nested setter.
    match(0x8935d0, bytes.fromhex('568bf1807e4d007418f30f1046480f2f05bc018f01760a8b4e586a01e8df7bffffc6464e005ec20400'))
    match(0x88bbcd, bytes.fromhex('6a018bcfffd285c00f95c08844240c'))
    match(0x88bbe1, bytes.fromhex('8b8ee4030000e8e4f5ffff'))
    match(0x88bc0a, bytes.fromhex('6a018bcfffd085c00f95c1884c240c'))
    match(0x88bc2e, bytes.fromhex('6a018bcfffd285c00f95c08844240c'))
    match(0x88bc4d, bytes.fromhex('8b8edc0300006a01e876f5ffff5fb0015ec20400'))
    match(0x88bcfd, bytes.fromhex('6a088bceffd23c010f82c6000000'))
    match(0x88bd16, bytes.fromhex('85c00f95c0884754'))
    match(0x88bd29, bytes.fromhex('85c00f95c1884f56'))
    match(0x88bd84, bytes.fromhex('d95f4c'))
    match(0x88bda8, bytes.fromhex('d95f486a00'))
    match(0x88bdd1, bytes.fromhex('c64757005fb0015ec20400'))
    match(0x88c148, bytes.fromhex('8b4e3057e89fffffff8b4e3457e896ffffff8b4e3857e88dffffff8b4e3c57e884ffffff5fb0015ec20400'))
    match(0x88c0f4, bytes.fromhex('e877ffffff'))
    match(0x88c102, bytes.fromhex('6a088bceffd285c07e2c'))
    match(0x88c115, bytes.fromhex('6a208bceffd28bf88b068b50046a208bceffd250578bcbe8af7efbff83ed0175da'))
    match(0x861e6d, bytes.fromhex('6a208bceffd28944240c'))
    match(0x861e81, bytes.fromhex('d900d95f4c'))
    match(0x861e8e, bytes.fromhex('6a208bceffd0'))
    match(0x861ea2, bytes.fromhex('d900d95f50'))
    match(0x861eaf, bytes.fromhex('6a208bceffd0'))
    match(0x861ec3, bytes.fromhex('d900d95f54'))
    match(0x861ed0, bytes.fromhex('6a208bceffd0'))
    match(0x861ee4, bytes.fromhex('d900d95f34'))
    match(0x861ef1, bytes.fromhex('6a018bceffd085c00f95c1884f5d5fb0015ec20400'))
    # The inspected four-word child references alcohol visual-effect assets,
    # and its update subtracts frame delta from+0x4c and clamps below zero.
    # These fields are not a justified mission-identity source.
    match(0x195bbb4, b'/cutscenes/FSefekty/FS_Alcohol_fadein\0')
    match(0x195bb8c, b'/cutscenes/FSefekty/FS_Alcohol_fadeOut\0')
    match(0x861a86, bytes.fromhex('6a0068b4bb9501'))
    match(0x861a9b, bytes.fromhex('6a00688cbb9501'))
    match(0x8b3580, bytes.fromhex('c706e0c99501c74630d8c99501'))
    match(0x8b3530, bytes.fromhex('894604'))
    match(0x861bea, bytes.fromhex('d864241c0f57c9d95c241cd944241cd9564cd9eedff1ddd87605f30f114e4c'))
    # Matching writer serializes the same four words/normalized flag.
    match(0x195c9e0+0x1c, struct.pack('<I', 0x861da0))
    for at, offset in ((0x861dac, 0x4c), (0x861dcf, 0x50),
                       (0x861df4, 0x54), (0x861e19, 0x34)):
        match(at, bytes.fromhex('f30f1047')+bytes([offset]))
    match(0x861e3e, bytes.fromhex('0fb64f5d8b068b10f7d91bc96a01518bceffd2'))
    # DATA26 stores a typed-record tree: vector traversal uses node+0x10;
    # value type6 dispatches the quest/objective-name lookup restore arm.
    match(0x18f4e84, struct.pack('<I', 0x49f540))
    match(0x49f55a, bytes.fromhex('8b4f0c56e86dfaffff'))
    match(0x49efed, bytes.fromhex('8b7f388b0733ed'))
    match(0x49f103, bytes.fromhex('8b7b108b4f44c1e90d'))
    match(0x4e694f, bytes.fromhex('894638c64015018b46388940048b463889008b4638894008'))
    match(0x4e6967, bytes.fromhex('6a18895e3c'))
    match(0x4d7dd4, struct.pack('<6I', 0x4d7d5e, 0x4d7d2b, 0x4d7ce0,
                              0x4d7d86, 0x4d7c11, 0x4d7d49))
    match(0x4d7bfb, bytes.fromhex('8b472083c0fe83f8050f879d010000ff2485d47d4d00'))
    match(0x4d7c58, bytes.fromhex('8d542418528bcde89c635600894708'))
    match(0x49f106, bytes.fromhex('8b4f44c1e90df6c1017458'))
    match(0x4d7d30, bytes.fromhex('6a208bceffd289470c8b068b50046a208bceffd2894708'))
    match(0x4d7d4e, bytes.fromhex('6a018bceffd285c00f95c0884708'))
    match(0x4d7d63, bytes.fromhex('6a018bceffd085c00f95c1884f09'))
    match(0x4d7d76, bytes.fromhex('6a018bceffd085c00f95c1884f08'))
    match(0x4d7d8b, bytes.fromhex('6a018bceffd085c00f95c1884f148b168b42046a208bceffd0894710'))

    # DATA26 belongs to the navigation owner, not a checkpoint ledger. The
    # known CNavigation singleton is installed by this exact constructor path.
    # Pin its position-marker factory, local ID, type6 objective registration,
    # tree insertion and symmetric name-token serialization before assigning
    # this association. No function is called and no live pointer is followed.
    match(0x4ee974, bytes.fromhex('e8577fffff33d285c00f95c2a34064ab01'))
    match(0x4e68f5, bytes.fromhex('c706ac828f01'))
    match(0x478792, bytes.fromhex('ff474c8b4f4c518bc8e870e0fdff'))
    match(0x45684d, bytes.fromhex('895040'))
    match(0x4787ae, bytes.fromhex('c7461c00000000d9006a00d91ed940046a0356d95e04'))
    match(0x4e6a8e, bytes.fromhex('e8ed1cf9ff8bf068a0010000c7462004000000'))
    match(0x4e6b1e, bytes.fromhex('8b5640c7463811000000895750'))
    match(0x4e6b73, bytes.fromhex('8b465085c0740f6a0050e8ee0bffffc7465000000000'))
    match(0x4e6fdf, bytes.fromhex('53e89b17f9ff8bf06a00568bcfc7462006000000c746440b000000896e08e8de08ffff'))
    match(0x4e7102, bytes.fromhex('8b4640'))
    match(0x4d78fb, bytes.fromhex('8b5020894424048d0424891424508d54240c5283c134e80ad5feff'))
    match(0x49f51c, struct.pack('<6I', 0x49f45b, 0x49f448, 0x49f49b,
                              0x49f47a, 0x49f400, 0x49f46e))
    match(0x49f400, bytes.fromhex('8b470885c074118b400885c0740a8b48248b50205152eb046a006a00'))
    match(0x49f41c, bytes.fromhex('8bcee84db4fcff8b7f0885ff74118b471c8b4f1850518bcee837b4fcff'))
    match(0x4d7c50, bytes.fromhex('85ed741b0bc2740c8d542418528bcde89c63560089470885c00f8538010000'))
    match(0x4d7c86, bytes.fromhex('57e8649df2ff83c404836c242001'))
    match(0x4d7caa, bytes.fromhex('89434c'))


    match(0x11ca1ae, bytes.fromhex('8b168d78ff8b4424248b580833c9395a087f33'))
    match(0x11ca1c1, bytes.fromhex('8b04be3958087c42'))


    match(0x11c4615, bytes.fromhex('bec59d1c81b9e83e8f01b04c69f693010001'))
    match(0x18f3ee8, b'LAST\0')
    match(0x11ca364, bytes.fromhex('4783ff0b7ca6'))
    # IDs 0..10 are initialized layers; 11 is the stream end marker, not
    # an additional active chapter/checkpoint layer. Preserve engine spelling.
    layers = (
        (0x11bc8f4, 0x190c0e4, 'LAYER_PREINIT'),
        (0x11bc8ff, 0x190c0d8, 'LAYER_INIT'),
        (0x11bc90a, 0x190c0c8, 'LAYER_CLEANUP'),
        (0x11bc915, 0x190c0b0, 'LAYER_DATA_DEPENDENT'),
        (0x11bc920, 0x190c098, 'LAYER_PREREQUISITIES'),
        (0x11bc92b, 0x190c08c, 'LAYER_DATA'),
        (0x11bc936, 0x190c078, 'LAYER_DEPENDENCIES'),
        (0x11bc941, 0x190c06c, 'LAYER_DONE'),
        (0x11bc94c, 0x190c05c, 'LAYER_POSTLOAD'),
        (0x11bc957, 0x190c048, 'LAYER_LOAD_FAILED'),
        (0x11bc962, 0x190c02c, 'LAYER_CHECK_SAVE_ENABLED'),
        (0x11bc96d, 0x190c020, 'LAYER_LAST'),
    )
    for instruction, address, name in layers:
        match(instruction, b'\xb8' + struct.pack('<I', address) + b'\xc3')
        match(address, name.encode('ascii') + b'\0')
    match(0x11bc8f0, bytes.fromhex('85c07506'))
    for index, (instruction, _, _) in enumerate(layers[1:], 1):
        match(instruction - 5, b'\x83\xf8' + bytes([index]) + b'\x75\x06')

    # Application's save callback and its missionNumber/missionPart accesses.
    # These are script progress candidates, not yet correlated checkpoint IDs.
    match(0x4e23aa, bytes.fromhex('8dbe94000000'))
    match(0x4e239d, bytes.fromhex('c706507d8f01'))
    match(0x4e241d, bytes.fromhex('89bebc00000089beb8000000'))
    match(0x4e23c5, bytes.fromhex('c707544f8f01'))
    match(0x18f4f54 + 4, struct.pack('<I', 0x507f60))
    match(0x473830, bytes.fromhex('8db79400000056e8646bd500'))
    match(0x473858, bytes.fromhex('8b0d480cac016a0856e83a6bd500'))
    match(0x507f60, bytes.fromhex('8b0d3828ab01e9c5fbffff'))
    match(0x507c8a, bytes.fromhex('8b0d24feab01d91c246848148f01e833050900'))
    match(0x507ca2, bytes.fromhex('8b0d24feab01d91c2468b0588f01e81b050900'))
    # Both INIT restore and the save writer update Application's progress cache.
    # The INIT branch may bypass these stores entirely via CGame slot+0x1c.
    match(0x507c70, bytes.fromhex('8b0d14feab018b118b421cffd084c00f85ba000000'))
    match(0x507cd3, bytes.fromhex('898bbc000000'))
    match(0x507ceb, bytes.fromhex('8993b8000000'))
    match(0x47399f, bytes.fromhex('8987bc000000'))
    match(0x4739bf, bytes.fromhex('898fb8000000'))
    match(0x507cf1, bytes.fromhex('8b0d14feab018b018b50146828968f01ffd284c07438'))
    match(0x18f9628, b'FirstCity\0')
    # A separate Application subobject is GAME_MAIN_FIRST, registered in INIT.
    # Do not confuse its load32 with the later Application POSTLOAD load33.
    match(0x4e23a8, bytes.fromhex('33db'))
    match(0x4e23e0, bytes.fromhex('8dbeac000000538bcfe8c2a7cd00c7076c4f8f01'))
    match(0x473814, bytes.fromhex('8b0d480cac016a018d87ac00000050e8786bd500'))
    match(0x18f4f6c, struct.pack('<II', 0x48be70, 0x48be80))
    match(0x48be70, bytes.fromhex('8b0d3828ab01e9957afeff'))
    match(0x48be80, bytes.fromhex('8b0d3828ab01e9857bfeff'))
    match(0x11bc990, bytes.fromhex('85c07506b8f4c39001c3'))
    match(0x190c3f4, b'GAME_MAIN_FIRST\0')
    match(0x11bcbe3, bytes.fromhex('897704895f08'))
    match(0x190af18 + 0x1c, struct.pack('<I', 0x5b5b30))
    match(0x5b5b30, bytes.fromhex('8b4104d1e883e001c3'))
    match(0x473af6, bytes.fromhex('ffd084c00f848a000000'))
    match(0x473b28, bytes.fromhex('d9442410d9442420dfe9ddd89ff6c4447a2c'))
    match(0x473b4a, bytes.fromhex(
        '9ff6c4447b38d9c0db85bc000000d9c9dfe9ddd89ff6c4447b0eddd85f5e5d32c05b83c40cc20400'))
    match(0x473b72, bytes.fromhex('518b0d24feab01d91c2468b0588f01e84a461200eb02ddd8'))
    match(0x473b8a, bytes.fromhex('e88136cf008b106a008bc88b42106a20ffd08b0d5cfeab018979288bce'))
    match(0x47395b, bytes.fromhex('8b0d24feab016848148f01e8d5461200'))
    match(0x47396f, bytes.fromhex('8b0d24feab0168b0588f01e8c1461200'))
    match(0x18f1448, b'missionNumber\0')
    match(0x18f58b0, b'missionPart\0')
    match(0x58b4b5, bytes.fromhex('8bb3b4040000'))
    match(0x58b4c4, bytes.fromhex('8d04768d7c8304'))
    match(0x58b4d0, bytes.fromhex('8b4ff483ef0c8d840bb8040000'))
    match(0x598056, bytes.fromhex('8d044066837c860c028d04867507d94008'))
    match(0x597ff4, bytes.fromhex('8bbeb404000083ff647c08'))
    match(0x5981f2, bytes.fromhex('8b5424108d04408d0486b9020000006689480c895008'))

    # Datastore's separately registered DATA reader. This restores a generic
    # variable table, not an independently verified loaded-checkpoint token.
    match(0x58b1a9, bytes.fromhex('8dbec02500006a118bcf'))
    match(0x58b1dc, bytes.fromhex('c70710aa9001893524feab01'))
    match(0x597fd0, bytes.fromhex('81c1c02500006a05518b0d480cac01e8bc23c300c20400'))
    match(0x190aa10, struct.pack('<III', 0x597d70, 0x597d80, 0x597d90))
    match(0x597d80, bytes.fromhex('8b0d24feab01e9a53cffff'))
    match(0x597d70, bytes.fromhex('8b0d24feab01e9053bffff'))
    match(0x58b880, bytes.fromhex('8b4424048378040553568b308bd90f858d010000'))
    match(0x58b896, bytes.fromhex('e875fbffff8b068b106a08bd01000000558bceffd2'))
    match(0x58b919, bytes.fromhex('0fb74f0833c090'))
    match(0x58b936, bytes.fromhex('0fb74f0a33c08d642400'))
    match(0x58b99b, bytes.fromhex('6a208b47048b168b12508bceffd2'))
    match(0x58ba18, bytes.fromhex('8bcee8717729015f5d5eb0015bc20400'))
    match(0x58ba30, bytes.fromhex('8b4424048378040553568b308bd90f8533010000'))
    match(0x58ba6e, bytes.fromhex('8983b404000085c0'))
    match(0x58bab5, bytes.fromhex('6689470833c0eb038d4900'))
    match(0x58bad5, bytes.fromhex('6689470a0fb747086683f802742e6683f80574286683f801'))
    match(0x58bb11, bytes.fromhex('6a208b168b42048bceffd08947044583c70c'))
    match(0x58bb4d, bytes.fromhex('89abb824000085ed7617'))
    match(0x58bb62, bytes.fromhex('88841fb8040000473bfd72e9'))
    match(0x58bb6e, bytes.fromhex('8bcee83b7629015f5d5eb0015bc20400'))

    # A distinct serialized QUEST_MANAGER, not an authorization source. The
    # selected object's +0x0c is a serialized lookup key, not yet a checkpoint.
    match(0x11bcac3, bytes.fromhex('83f81c7506b84cc29001c3'))
    match(0x190c24c, b'QUEST_MANAGER\0')
    match(0xa224d0, bytes.fromhex('566a1c8bf1e8d6a67900c706ccae9601'))
    match(0xef96d0, bytes.fromhex('b9d8fecb01e81685baff'))
    match(0xaa1c0d, bytes.fromhex('c707ccae9601c7470c00000000'))
    match(0x196aecc, struct.pack('<III', 0xa995b0, 0xaa1ef0, 0xa3de80))
    match(0xaab50e, bytes.fromhex('897610'))
    match(0xaab526, bytes.fromhex('68a0dea3005668aa0000008bc88b421c6a1bffd0'))
    match(0xa3dea0, bytes.fromhex('568d71048b0d480cac016a0256e8eec47800'))
    match(0xa3deb2, bytes.fromhex('8b0d480cac016a0356e8e0c47800'))
    match(0xa3dec0, bytes.fromhex('8b0d480cac016a0656e8d2c478005ec20400'))
    match(0xaa1ef0, bytes.fromhex('8b490ce9a8feffff'))
    match(0xaa1db8, bytes.fromhex('83f802751c'))
    match(0xaa1dd9, bytes.fromhex('83f8030f8599000000'))
    match(0xaa1e03, bytes.fromhex('56e88778ffff8b480c83c404'))
    match(0xaa1e6a, bytes.fromhex('8b4010894320'))
    match(0xaa1e7b, bytes.fromhex('83f8067529'))
    match(0xa996d0, bytes.fromhex('6a208bceffd289470c'))
    match(0xaa1bf9, bytes.fromhex('8d7e046a1c8bcfc70694c39601'))
    match(0xaa1c4f, bytes.fromhex('8946188848158b46188940048b461889008b4618894008'))
    match(0xa92dc4, bytes.fromhex('c70194be9601894108894114'))
    match(0xa5b001, bytes.fromhex('8b51048b420480781500'))
    match(0xa5b015, bytes.fromhex('39700c76058b4008eb048bd08b00'))
    quest_states = (
        ('IN_PROGRESS', 0x196b6c8, 0xa32270, 0xa3227f, 0, None),
        ('TIMEOUT', 0x196b6e4, 0xa322e0, 0xa322ef, 1, None),
        ('FINISHED', 0x196b6fc, 0xa32320, 0xa3232f, 2, 0x18f121c),
        ('UNCOMPLETED', 0x196b714, 0xa32360, 0xa3236f, 3, 0x18f12ec),
        ('FAILED', 0x196b730, 0xa323a0, 0xa323af, 4, 0x18f80d0),
        ('CANCELED', 0x196b744, 0xa323e0, 0xa323ef, 5, 0x18f12e8),
    )
    for index, (name, string, getter, load, value, constant) in enumerate(quest_states):
        match(string, ('E_QUESTSTATE_' + name).encode() + b'\0')
        match(0x1aa9658 + index * 16, struct.pack('<4I', string, getter, string, 0xa322a0))
        if constant is None:
            match(load, bytes.fromhex('d9ee' if value == 0 else 'd9e8'))
        else:
            match(load, b'\xd9\x05' + struct.pack('<I', constant))
            match(constant, struct.pack('<f', value))
    for table, name, function in ((0x1aa9940, b'GetState\0', 0xa46f10),
                                  (0x1aa9948, b'SetState\0', 0xa46f40)):
        match(table + 4, struct.pack('<I', function))
        match(struct.unpack('<I', read(table, 4))[0], name)
    match(0xa46f20, bytes.fromhex('8b40148d4c2410515689442418e82eb1feff'))
    match(0xa32060, bytes.fromhex('8b442408f30f2a00518b4c2408f30f11042451e8d812baff'))
    match(0xa46f5d, bytes.fromhex('508bcfe83b70ffff'))
    match(0xa3dfa0, bytes.fromhex('8b442404568bf189461483f804'))
    objective_states = (
        ('IN_PROGRESS', 0x196b674, 0xa31e00, 0xa31e0f, 0),
        ('FINISHED', 0x196b694, 0xa31e70, 0xa31e7f, 1),
        ('FAILED', 0x196b6b0, 0xa31eb0, 0xa31ebf, 2),
    )
    for index, (name, string, getter, load, value) in enumerate(objective_states):
        match(string, ('E_OBJECTIVESTATE_' + name).encode() + b'\0')
        match(0x1aa9620 + index * 16, struct.pack('<4I', string, getter, string, 0xa31e30))
        if value < 2:
            match(load, bytes.fromhex('d9ee' if value == 0 else 'd9e8'))
        else:
            match(load, bytes.fromhex('d9051c128f01'))
    match(0xa46ec0, bytes.fromhex('8b400c8d4c2410515689442418e81eadfeff'))
    match(0xa46efd, bytes.fromhex('89470c'))
    match(0xa2284a, bytes.fromhex('89480833c9c700d8ae960189480c895010'))
    match(0xa996d6, bytes.fromhex('89470c'))
    match(0xa99780, bytes.fromhex('8d5f34894424105756e8324bfaff'))
    match(0xa3dfe0, bytes.fromhex('8b413c2b4138c1f802c3'))
    # AddObjective converts its text argument, allocates a fresh 32-byte child,
    # then appends its pointer. No text-ID uniqueness lookup precedes allocation.
    match(0xa99666, bytes.fromhex('6a0a6a00578bf1e850be3d0083c40c57508bcee842ffffff'))
    match(0xa995c5, bytes.fromhex('6a208bd9e8628296ff'))
    match(0xa995d5, bytes.fromhex('8b4c244c51538bc8e85e92f8ff'))
    match(0xa99614, bytes.fromhex('893a83c204895108'))
    # Name lookup is a reverse vector scan comparing both stored token words.
    match(0x1aa9980, struct.pack('<2I', 0x196c2e0, 0xa53f00))
    match(0x196c2e0, b'FindObjectiveByName\0')
    match(0xa4de5f, bytes.fromhex('e86cf2dc008d4c2404518bcee89001ffff'))
    match(0xa3e020, bytes.fromhex('8b4ffc83ef04534ee8e348feff84c0750d'))
    match(0xa22910, bytes.fromhex('8b51188b4424043b1075108b491c3b48047508'))
    match(0xa22900, bytes.fromhex('83c118e9c8a7df00'))
    # Name conversion: empty=>0, nonzero-leading unsigned decimal if it fits,
    # otherwise FNV-1-64. This is multiply-before-XOR, not FNV-1a.
    match(0x181d0dd, bytes.fromhex('e82efeffff83c4088906895604'))
    match(0x181cf28, bytes.fromhex('3c305356570f8e8f0000003c390f8f87000000'))
    match(0x181cf60, bytes.fromhex('81fb99999919775a720881ff999999997750'))
    match(0x181cf72, bytes.fromhex('81ff99999999750d81fb999999197505803e357f3b'))
    match(0x181cf87, bytes.fromhex('6a006a0a5357e82e6265ff'))
    match(0x181cfcd, bytes.fromhex('68e49cf2cb682523228455e853f8bffe'))
    match(0x181cff0, bytes.fromhex('33c033d25dc3'))
    match(0x41c845, bytes.fromhex('680001000068b30100005250e86a69a500'))
    match(0x41c856, bytes.fromhex('8bc80fb6c38a5e018bfa994633c833fa'))
    match(0xe74270, bytes.fromhex('8b0d300eab010fb7044183e004'))
    match(0x1ab0e30, struct.pack('<I', 0x1a6e2d0))
    default_classes = struct.unpack('<128H', read(0x1a6e2d0, 256))
    if [i for i, flags in enumerate(default_classes) if flags & 4] != list(range(48, 58)):
        raise ValueError('Default ASCII numeric predicate does not match')
    # Save/read reconstructs a fresh child and restores state and name token.
    match(0xa3e274, bytes.fromhex('8b4f108b068b106a20518bceffd2'))
    match(0xa3e2a4, bytes.fromhex('8b4f1c8b571851528bcee8bdc5a2ff'))
    match(0xa3e2dc, bytes.fromhex('6a208bf8e84b359cff'))
    match(0xa3e2ec, bytes.fromhex('8b4c241057518bc8e84745feff'))
    match(0xa3e31c, bytes.fromhex('89470ce8ecc6a2ff89471889571c'))
    match(0xa99787, bytes.fromhex('5756e8324bfaff'))

    return dict(schema=1, sha256=EXPECTED, game_api_calls=0, memory_writes=0,
                mode_values={name: value for _, _, name, _, value in modes},
                playing_chapter_is_chapter_number=False,
                save_interface_address='01cc395c',
                candidate_interface_offset=0x68, candidate_main_offset=0x6c,
                candidate_absolute_address='01cc39c4',
                candidate_may_precede_save_data_result=True,
                candidate_operation_writer='00b40835',
                neighboring_clear_main_offset=0x68,
                load_operation_vtable='0197343c',
                load_operation_save_id_offset=8,
                continue_selector='011c3690',
                continue_category1_ids='1 or100..1999',
                continue_rank_offset=0x0c,
                continue_rank_order='unsigned strictly greater; first tie wins; zero never selected',
                continue_rank_timestamp_verified=False,
                continue_return_is_world_ready=False,
                load_operation_update='00b40570',
                load_operation_result_ignored_by_owner=True,
                load_reader_zero_followup_vtable='01973464',
                load_reader_zero_path_returns_true=True,
                load_followup_update='00b3fcb0',
                load_followup_callback_methods=['00b2cc70', '00b2cdb0'],
                load_followup_shared_update='00b3e850',
                load_followup_service_callback='00b3e8e0',
                load_followup_callback_argument_is_success=False,
                load_followup_menu_singleton_pointer='01cbac28',
                load_followup_menu_activate_screen_call='008fd7f3',
                load_followup_terminal_update='00b2cc30',
                load_operation_return_is_world_ready=False,
                load_operation_absence_is_world_ready=False,
                load_request_mode_interface_offset=0x64,
                lua_save_binding='00ad6620',
                lua_save_request_method='00b6e130',
                lua_save_object_lookup='00b4efc0',
                lua_save_ticket_counter='01aabaa0',
                lua_save_ticket_is_completion=False,
                lua_save_durable_completion_verified=False,
                save_queue_update_method='00b6a6d0',
                save_queue_notification_branch='00b6a8bd',
                save_queue_notify_method='011e7680',
                save_queue_notification_is_disk_success=False,
                save_backend_vtable='0190c6b4',
                save_backend_write_method='011ca700',
                save_backend_return_codes={'0': 'normal path', '-1': 'write count mismatch',
                                           '-2': 'setup/open/preflight failure'},
                save_backend_close_result_verified=False,
                save_backend_durability_verified=False,
                save_backend_read_method='011c3340',
                save_backend_shared_stream_offset=0x20,
                save_file_checksum='signed-byte DJB2-32 seed5381 multiply33',
                save_file_checksum_method='01871fe0',
                save_stream_capacity_is_payload_extent=False,
                save_file_envelope_is_loaded_checkpoint=False,
                save_reader_layer_failure_may_return_true=True,
                loaded_mission_confirmation=False,
                cgame_restore_callback='005977a0',
                cgame_restore_virtual_slot=0x30,
                cgame_restore_handler='0058a740',
                cgame_restore_handler_is_empty=True,
                restore_event_context_type_verified=False,
                save_service_vtable='0190c70c',
                save_service_read_method='011c59a0',
                save_layer_read_dispatcher='011c4600',
                save_layers={str(i): name for i, (_, _, name) in enumerate(layers)},
                save_layer_callbacks_verified=False,
                application_postload_event33_inside_callback=True,
                postload_dispatch_can_continue_after_callback=True,
                postload_reader31_missing_object_may_return_true=True,
                data_restore_reader26='004d7e20',
                data_restore_reader26_prefix_bits=8,
                data_restore_reader26_prefix_value=1,
                data_restore_reader26_can_discard_unresolved_entry=True,
                data_restore_reader23='00882750',
                data_restore_reader23_child_read_slot=0x20,
                data_restore_reader23_child_write_slot=0x1c,
                data_restore_reader23_serialized_word_offset=0xb4,
                data_restore_reader23_serialized_word_bits=32,
                data_restore_child_tables_pinned=len(child_readers),
                data_restore_child_noop_reader='00841170',
                data_restore_child_noop_table_count=11,
                data_restore_child_raw_fields_reader='00861e60',
                data_restore_child_raw_word_offsets=[0x4c, 0x50, 0x54, 0x34],
                data_restore_child_raw_flag_offset=0x5d,
                data_restore_child_field_semantics_verified=False,
                data_restore_child_alcohol_effect_asset_association=True,
                data_restore_typed_record_value_type_offset=0x20,
                data_restore_typed_record_type6_objective_offset=8,
                data_restore_typed_record_owner_association='navigation',
                data_restore_typed_record_owner_singleton='01ab6440',
                data_restore_typed_record_type6_role='objective_navigation_marker',
                data_restore_typed_record_local_id_offset=0x40,
                data_restore_typed_record_local_id_counter_offset=0x4c,
                data_restore_typed_record_type6_missing_link_discards_record=True,
                data_restore_typed_record_identity_verified=False,
                data_restore_child_bit_delegate_may_ignore_argument=True,
                data_restore_reader23_empty_vector_may_return_true=True,
                data_restore_reader23_child_false_aborts=True,
                data_restore_owner_lifetime_verified=False,
                data_restore_teardown_unregister_precedes_contents=True,
                data_restore_unregister_success_verified=False,
                data_restore_serialized_word_semantics_verified=False,
                event33_is_all_layers_success_barrier=False,
                application_progress_read_callback='00507b30',
                script_variables_global='01abfe24',
                script_progress_names=['missionNumber', 'missionPart'],
                script_progress_checkpoint_mapping_verified=False,
                application_progress_cache_offsets=[0xb8, 0xbc],
                application_progress_cache_written_by=['INIT reader', 'save writer'],
                application_progress_cache_is_restore_completion=False,
                application_main_first_vtable='018f4f6c',
                application_main_first_reader='00473a10',
                application_main_first_layer=1,
                application_main_first_load32_inside_init=True,
                application_main_first_is_all_layers_success_barrier=False,
                datastore_save_callback_vtable='0190aa10',
                datastore_save_registered_layer=5,
                datastore_save_read_callback='0058ba30',
                datastore_save_write_callback='0058b880',
                datastore_save_prefix_byte=1,
                datastore_callback_subobject_offset=0x25c0,
                datastore_restored_count_offset=0x4b4,
                datastore_restored_pool_offset=0x4b8,
                datastore_restored_pool_length_offset=0x24b8,
                datastore_read_success_is_world_completion=False,
                quest_manager_static_address='01cbfed8',
                quest_save_callback_vtable='0196aecc',
                quest_save_registered_layers=[2, 3, 6],
                quest_save_read_callback='00aa1da0',
                quest_selected_object_offset=0x20,
                quest_serialized_lookup_key_offset=0x0c,
                quest_lookup_key_is_checkpoint_verified=False,
                quest_script_state_values={name: value for name, _, _, _, value, _ in quest_states},
                quest_state_getter_offset=0x14,
                quest_state_setter_has_manager_callbacks=True,
                objective_script_state_values={name: value for name, _, _, _, value in objective_states},
                objective_state_getter_offset=0x0c,
                objective_parent_offset=8, objective_text_id_offset=0x10,
                objective_text_id_is_unique=False,
                objective_add_allocates_new_instance=True,
                objective_name_token_offset=0x18,
                objective_name_token_unique_verified=False,
                objective_name_hash='FNV-1-64 multiply-before-XOR',
                objective_name_numeric_first_byte='1..9',
                objective_name_numeric_overflow='whole-string hash fallback',
                objective_name_default_ascii_digit_class_verified=True,
                objective_name_runtime_locale_verified=False,
                objective_name_lookup_order='reverse_vector',
                objective_restore_allocates_new_instance=True,
                objective_save_method='00a3e260',
                objective_restore_method='00a3e2c0',
                quest_objective_vector_begin_offset=0x38,
                candidate_meaning_verified=False,
                candidate_lifetime_verified=False, world_identity_verified=False)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('exe', type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(audit(args.exe), indent=2))
    except (OSError, ValueError, struct.error) as error:
        parser.exit(1, f'Story audit refused: {error}\n')
