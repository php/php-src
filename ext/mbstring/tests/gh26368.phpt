--TEST--
GH-26368 (mb_decode_mimeheader() with internal encoding UUENCODE inserts NUL bytes into the output)
--EXTENSIONS--
mbstring
--INI--
error_reporting=E_ALL & ~E_DEPRECATED
--FILE--
<?php
/* mb_decode_mimeheader() sends the decoded text to the encoder in small pieces,
 * including single spaces */
mb_internal_encoding('UUENCODE');
var_dump(mb_decode_mimeheader("a\r\n b"));
var_dump(mb_decode_mimeheader("abcd\r\n e"));
var_dump(mb_decode_mimeheader("=?UTF-8?B?YQ==?= =?UTF-8?B?Yg==?= c"));
var_dump(mb_decode_mimeheader("x =?UTF-8?Q?y?=\r\n z"));

$failures = 0;
for ($i = 1; $i <= 7; $i++) {
	for ($j = 1; $j <= 7; $j++) {
		$input = str_repeat('a', $i) . "\r\n " . str_repeat('b', $j);
		mb_internal_encoding('UUENCODE');
		$got = mb_decode_mimeheader($input);
		mb_internal_encoding('UTF-8');
		$expected = mb_convert_encoding(str_repeat('a', $i) . ' ' . str_repeat('b', $j), 'UUENCODE', 'UTF-8');
		if ($got !== $expected) {
			echo "Mismatch for ", json_encode($input), ": ", json_encode($got), " !== ", json_encode($expected), "\n";
			$failures++;
		}
	}
}
echo "Mismatches: $failures\n";
?>
--EXPECT--
string(26) "begin 0644 filename
#82!B
"
string(30) "begin 0644 filename
&86)C9"!E
"
string(30) "begin 0644 filename
$86(@8P``
"
string(30) "begin 0644 filename
%>"!Y('H`
"
Mismatches: 0
