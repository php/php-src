--TEST--
SJIS-mac encoder resumes the first transcoding hint sequence when the codepoints arrive in separate calls
--EXTENSIONS--
mbstring
--FILE--
<?php
// mb_decode_mimeheader() passes each encoded word to the encoder separately,
// so one encoded word per codepoint splits the sequence across calls.
function split_encode(string $utf8): string {
    $words = array_map(fn($c) => '=?UTF-8?B?' . base64_encode($c) . '?=', mb_str_split($utf8, 1, 'UTF-8'));
    return mb_decode_mimeheader(implode(' ', $words));
}
mb_internal_encoding('SJIS-mac');

// U+F860 U+0030 U+002E is the first entry of the transcoding hint table
var_dump(bin2hex(split_encode("\u{F860}0.")));
var_dump(bin2hex(mb_convert_encoding("\u{F860}0.", 'SJIS-mac', 'UTF-8')));

// Every SJIS-mac character that decodes to more than one codepoint
$wrong = 0;
for ($b1 = 0x81; $b1 <= 0xFC; $b1++) {
    for ($b2 = 0x40; $b2 <= 0xFC; $b2++) {
        $sjis = chr($b1) . chr($b2);
        $utf8 = mb_convert_encoding($sjis, 'UTF-8', 'SJIS-mac');
        if (mb_strlen($utf8, 'UTF-8') > 1 && !str_contains($utf8, '?') && split_encode($utf8) !== $sjis) {
            echo bin2hex($sjis), "\n";
            $wrong++;
        }
    }
}
var_dump($wrong);
?>
--EXPECT--
string(4) "8591"
string(4) "8591"
int(0)
