--TEST--
grapheme_trim(), grapheme_ltrim(), grapheme_rtrim() validation, TypeError, ValueError, intl errors, and exceptions
--EXTENSIONS--
intl
--FILE--
<?php

// TypeError for non-string elements in $characters (including when $string is empty or invalid UTF-8)
foreach ([
    fn() => grapheme_trim("abc", [123]),
    fn() => grapheme_ltrim("", [null]),
    fn() => grapheme_rtrim("\xFF", [new stdClass()]),
    fn() => grapheme_trim("abc", ["a", ["b"]]),
] as $case) {
    try {
        $case();
        echo "FAIL expected TypeError\n";
    } catch (TypeError $e) {
        echo $e::class . ": " . $e->getMessage() . "\n";
    }
}

// ValueError for empty string or multi-cluster elements in $characters (including when $string is empty)
foreach ([
    fn() => grapheme_trim("abc", [""]),
    fn() => grapheme_ltrim("", [""]),
    fn() => grapheme_trim("abc", ["ab"]),
    fn() => grapheme_rtrim("", ["\n\r"]),
    fn() => grapheme_trim("abc", ["a\u{0301}b"]),
    fn() => grapheme_trim("abc", ["\u{1F1FB}\u{1F1F3}\u{1F1FB}"]),
] as $case) {
    try {
        $case();
        echo "FAIL expected ValueError\n";
    } catch (ValueError $e) {
        echo $e::class . ": " . $e->getMessage() . "\n";
    }
}

// Invalid UTF-8 sequences
$invalidUtf8 = [
    '0xff'            => "\xFF",
    'trunc_2byte'     => "\xC2",
    'trunc_3byte'     => "\xE2\x82",
    'trunc_4byte'     => "\xF0\x9F\x98",
    'overlong'        => "\xC0\xAF",
    'surrogate'       => "\xED\xA0\x80",
    'above_max'       => "\xF4\x90\x80\x80",
    'lone_cont'       => "\x80",
    'hidden_in_mid'   => "  a\xFFb  ",
];

$allInvalidRejected = true;
foreach ($invalidUtf8 as $name => $bad) {
    foreach (['grapheme_trim', 'grapheme_ltrim', 'grapheme_rtrim'] as $fn) {
        if ($fn($bad) !== false || intl_get_error_code() !== U_INVALID_CHAR_FOUND) {
            echo "FAIL string $name in $fn code=" . intl_get_error_code() . "\n";
            $allInvalidRejected = false;
        }
        if ($fn("abc", [$bad]) !== false || intl_get_error_code() !== U_INVALID_CHAR_FOUND) {
            echo "FAIL chars $name in $fn code=" . intl_get_error_code() . "\n";
            $allInvalidRejected = false;
        }
    }
}
var_dump($allInvalidRejected);

// Strict validation even when the other argument is empty
foreach (['grapheme_trim', 'grapheme_ltrim', 'grapheme_rtrim'] as $fn) {
    var_dump($fn("", ["\xFF"]));
    var_dump(intl_get_error_code() === U_INVALID_CHAR_FOUND);
    var_dump($fn("\xFF", []));
    var_dump(intl_get_error_code() === U_INVALID_CHAR_FOUND);
}

// Verify error message format
var_dump(intl_get_error_message());

// Subsequent valid call resets intl error state
var_dump(grapheme_trim("  ok  "));
var_dump(intl_get_error_code() === U_ZERO_ERROR);

// intl.use_exceptions throws IntlException
ini_set('intl.use_exceptions', '1');
foreach ([
    fn() => grapheme_trim("\xFF"),
    fn() => grapheme_ltrim("", ["\xFF"]),
    fn() => grapheme_rtrim("\xFF", []),
] as $case) {
    try {
        $case();
        echo "FAIL expected IntlException\n";
    } catch (IntlException $e) {
        echo $e::class . ": " . $e->getMessage() . "\n";
    }
}
ini_set('intl.use_exceptions', '0');

// Reflection signature verification
foreach (['grapheme_trim', 'grapheme_ltrim', 'grapheme_rtrim'] as $fn) {
    $rf = new ReflectionFunction($fn);
    $params = $rf->getParameters();
    echo $rf->getName(), '(',
        $params[0]->getType(), ' $', $params[0]->getName(), ', ',
        $params[1]->getType(), ' $', $params[1]->getName(), ' = ',
        var_export($params[1]->getDefaultValue(), true), '): ',
        $rf->getReturnType(), "\n";
}

?>
--EXPECT--
TypeError: grapheme_trim(): Argument #2 ($characters) must only contain string values
TypeError: grapheme_ltrim(): Argument #2 ($characters) must only contain string values
TypeError: grapheme_rtrim(): Argument #2 ($characters) must only contain string values
TypeError: grapheme_trim(): Argument #2 ($characters) must only contain string values
ValueError: grapheme_trim(): Argument #2 ($characters) must only contain single extended grapheme clusters
ValueError: grapheme_ltrim(): Argument #2 ($characters) must only contain single extended grapheme clusters
ValueError: grapheme_trim(): Argument #2 ($characters) must only contain single extended grapheme clusters
ValueError: grapheme_rtrim(): Argument #2 ($characters) must only contain single extended grapheme clusters
ValueError: grapheme_trim(): Argument #2 ($characters) must only contain single extended grapheme clusters
ValueError: grapheme_trim(): Argument #2 ($characters) must only contain single extended grapheme clusters
bool(true)
bool(false)
bool(true)
bool(false)
bool(true)
bool(false)
bool(true)
bool(false)
bool(true)
bool(false)
bool(true)
bool(false)
bool(true)
string(78) "grapheme_rtrim(): Invalid UTF-8 in argument #1 ($string): U_INVALID_CHAR_FOUND"
string(2) "ok"
bool(true)
IntlException: grapheme_trim(): Invalid UTF-8 in argument #1 ($string)
IntlException: grapheme_ltrim(): Invalid UTF-8 in argument #2 ($characters)
IntlException: grapheme_rtrim(): Invalid UTF-8 in argument #1 ($string)
grapheme_trim(string $string, ?array $characters = NULL): string|false
grapheme_ltrim(string $string, ?array $characters = NULL): string|false
grapheme_rtrim(string $string, ?array $characters = NULL): string|false
