--TEST--
MessageFormatter: a default time zone that ICU does not know only matters for date and time arguments
--EXTENSIONS--
intl
--SKIPIF--
<?php
foreach (DateTimeZone::listIdentifiers(DateTimeZone::ALL_WITH_BC) as $id) {
    if (IntlTimeZone::createTimeZone($id)->getID() === 'Etc/Unknown') {
        return;
    }
}
die('skip every PHP time zone is known to this ICU');
?>
--FILE--
<?php
foreach (DateTimeZone::listIdentifiers(DateTimeZone::ALL_WITH_BC) as $id) {
    if (IntlTimeZone::createTimeZone($id)->getID() === 'Etc/Unknown') {
        date_default_timezone_set($id);
        break;
    }
}

$mf = new MessageFormatter('en', 'Total: {0, number}');
var_dump($mf->format([5]), $mf->parse('Total: 5'));

$mf = new MessageFormatter('en', '{0, date, HH:mm}');
try {
    $mf->format([0]);
} catch (IntlException $e) {
    echo $e::class, ': ', $e->getMessage(), PHP_EOL;
}

foreach ([
    fn($source) => $mf->parse($source),
    fn($source) => MessageFormatter::parseMessage('en', '{0, date, HH:mm}', $source),
] as $parse) {
    var_dump($parse("\xFF"));
    echo intl_error_name(intl_get_error_code()), PHP_EOL;
    try {
        var_dump($parse('19:00'));
    } catch (IntlException $e) {
        echo $e::class, ': ', $e->getMessage(), PHP_EOL;
    }
}
?>
--EXPECTF--
string(8) "Total: 5"
array(1) {
  [0]=>
  int(5)
}
IntlException: MessageFormatter::format(): No such time zone: "%s"
bool(false)
U_INVALID_CHAR_FOUND
IntlException: MessageFormatter::parse(): No such time zone: "%s"
bool(false)
U_INVALID_CHAR_FOUND
IntlException: MessageFormatter::parseMessage(): No such time zone: "%s"
