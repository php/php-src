--TEST--
FILTER_VALIDATE_URL accepts every percent-encoded byte in the user and password
--EXTENSIONS--
filter
--FILE--
<?php
$urls = [
    // The first hex digit is a letter: bytes 0xA0 to 0xFF
    "http://caf%C3%A9@example.com/",
    "http://user:p%C3%A4ss@example.com/",
    "http://%e2%82%ac:%FF@example.com/",
    // The first hex digit is a digit
    "http://a%41:%3A@example.com/",
    // Not percent-encoding
    "http://a%G1@example.com/",
    "http://a%CG@example.com/",
    "http://a%C@example.com/",
    "http://a%@example.com/",
    "http://user:%A@example.com/",
];
foreach ($urls as $url) {
    var_dump(filter_var($url, FILTER_VALIDATE_URL));
}
?>
--EXPECT--
string(29) "http://caf%C3%A9@example.com/"
string(34) "http://user:p%C3%A4ss@example.com/"
string(33) "http://%e2%82%ac:%FF@example.com/"
string(28) "http://a%41:%3A@example.com/"
bool(false)
bool(false)
bool(false)
bool(false)
bool(false)
