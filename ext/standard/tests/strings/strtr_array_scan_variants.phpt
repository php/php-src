--TEST--
strtr() array mode across single-byte, SIMD, bitset, and long-key scans
--FILE--
<?php
var_dump(strtr('abcdefghijklmnopqrstuvwxyz0123456789 {a} tail', ['{a}' => 'X', '{b}' => 'Y']));
var_dump(strtr('0123456789abcdef<tag>&"q">0123456789abcdef', ['<' => '[', '>' => ']', '&' => '+', '"' => "'"]));
var_dump(strtr('alpha beta gamma delta epsilon zeta', [
    'alpha' => '1',
    'beta' => '2',
    'gamma' => '3',
    'delta' => '4',
    'epsilon' => '5',
    'zeta' => '6',
]));
$longKey = str_repeat('K', 300);
var_dump(strtr("pre-{$longKey}-post", [$longKey => 'LONG', 'pre' => 'P']));
var_dump(strtr('id=12345 and 0', [12345 => 'N', 0 => 'Z', '' => 'ignored']));
var_dump(strtr(str_repeat('x', 64), ['{a}' => '1', '{b}' => '2']) === str_repeat('x', 64));
foreach ([255, 256, 257] as $n) {
    $k = str_repeat('k', $n);
    var_dump(strtr("<{$k}>[{$k}k]", [$k => 'L', $k . 'k' => 'M', '<' => '(']));
}

var_dump(strtr('あいうえおあいうえおんあ', ['あ' => 'A', 'う' => 'U', 'お' => 'O']));
var_dump(strtr('съешь ещё этих мягких булок', ['а' => 'a', 'е' => 'e', 'ё' => 'yo', 'ъ' => '', 'ь' => '', 'с' => 's', 'ш' => 'sh']));
var_dump(strtr('aaabaaabaaabaaabaaab', ['aa' => 'X', 'ab' => 'Y', 'ba' => 'Z']));
var_dump(strtr('ab', ['ab' => '', 'cd' => 'x']));
var_dump(strtr('0123456789abcdef&<>"\'0123456789abcdef', ['&' => '&amp;', '<' => '&lt;', '>' => '&gt;', '"' => '&quot;', "'" => '&#39;']));

$maps = [
    ['{a}' => '1', '{b}' => '2'],
    ['ab' => '1', 'cd' => '2'],
    ['ab' => '1', 'cd' => '2', 'ef' => '3'],
    ['ab' => '1', 'cd' => '2', 'ef' => '3', 'gh' => '4'],
    ['a' => '1', 'b' => '2', 'c' => '3', 'd' => '4', 'e' => '5'],
];
foreach ($maps as $idx => $map) {
    $keys = array_keys($map);
    $k0 = $keys[0];
    foreach ([0, 1, 14, 15, 16, 17, 31, 32] as $pad) {
        $s = str_repeat('x', $pad) . $k0 . 'x' . $k0;
        $got = strtr($s, $map);
        $exp = str_repeat('x', $pad) . $map[$k0] . 'x' . $map[$k0];
        if ($got !== $exp) {
            echo "MISMATCH map={$idx} pad={$pad}: got={$got} exp={$exp}\n";
        }
    }
}
echo "BOUNDARIES OK\n";
$long = str_repeat('d', 19);
var_dump(strtr("xxa?ababcabc{$long}ab", ['ab' => 'B', 'abc' => 'C', 'bc' => 'X', $long => 'D']));
?>
--EXPECTF--
string(43) "abcdefghijklmnopqrstuvwxyz0123456789 X tail"
string(42) "0123456789abcdef[tag]+'q']0123456789abcdef"
string(11) "1 2 3 4 5 6"
string(11) "P-LONG-post"

Warning: strtr(): Ignoring replacement of empty string in %s on line %d
string(10) "id=N and Z"
bool(true)
string(6) "(L>[M]"
string(6) "(L>[M]"
string(6) "(L>[M]"
string(22) "AいUえOAいUえOんA"
string(43) "sesh eщyo этих мягких булок"
string(10) "XYXYXYXYXY"
string(0) ""
string(56) "0123456789abcdef&amp;&lt;&gt;&quot;&#39;0123456789abcdef"
BOUNDARIES OK
string(9) "xxa?BCCDB"
