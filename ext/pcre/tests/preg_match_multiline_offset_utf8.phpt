--TEST--
Multiline ^ matches after a newline that directly precedes the offset in UTF-8 mode
--FILE--
<?php

$newlines = [
    'LF' => "\n",
    'CR' => "\r",
    'CRLF' => "\r\n",
    'NEL' => "\u{85}",
    'LS' => "\u{2028}",
    'PS' => "\u{2029}",
];

foreach ([0, 1] as $jit) {
    ini_set('pcre.jit', $jit);
    echo "pcre.jit=$jit\n";

    /* The comment keeps the two modes apart in the pattern cache. */
    foreach (['ANYCRLF', 'ANY'] as $type) {
        echo "$type:";
        foreach ($newlines as $name => $newline) {
            $offset = strlen("a$newline");
            echo " $name=", preg_match("/(*$type)^b(?#$jit)/um", "a{$newline}b", $m, 0, $offset);
            echo preg_match("/(*$type)(?<=^b)c(?#$jit)/um", "a{$newline}bc", $m, 0, $offset + 1);
        }
        echo "\n";
    }

    $subject = "# one\n# two\r\n# three\nend\n";
    $offset = 0;
    while (preg_match("/(*ANYCRLF)^#.*\R(?#$jit)/um", $subject, $m, PREG_OFFSET_CAPTURE, $offset)) {
        echo json_encode($m[0]), "\n";
        $offset = $m[0][1] + strlen($m[0][0]);
    }
}

echo "Invalid UTF-8 before the offset\n";
ini_set('pcre.jit', 0);
foreach (["\x80", "\x80\x80", "\n\x80", "\xe2\x80", "\x85", "\x80\xa8", "\xf0"] as $prefix) {
    var_dump(preg_match('/(*ANY)^b(?#0)/um', "{$prefix}b", $m, 0, strlen($prefix)));
}

?>
--EXPECT--
pcre.jit=0
ANYCRLF: LF=11 CR=11 CRLF=11 NEL=00 LS=00 PS=00
ANY: LF=11 CR=11 CRLF=11 NEL=11 LS=11 PS=11
["# one\n",0]
["# two\r\n",6]
["# three\n",13]
pcre.jit=1
ANYCRLF: LF=11 CR=11 CRLF=11 NEL=00 LS=00 PS=00
ANY: LF=11 CR=11 CRLF=11 NEL=11 LS=11 PS=11
["# one\n",0]
["# two\r\n",6]
["# three\n",13]
Invalid UTF-8 before the offset
int(0)
int(0)
int(0)
int(0)
int(0)
int(0)
int(0)
