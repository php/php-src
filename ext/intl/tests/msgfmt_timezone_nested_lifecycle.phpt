--TEST--
MessageFormatter: PHP's default time zone reaches every date format, also after setPattern(), clone and a new __construct()
--EXTENSIONS--
intl
--INI--
date.timezone=Asia/Tokyo
--ENV--
TZ=UTC
--FILE--
<?php
$d = new DateTimeImmutable('2023-03-27 10:00:00', new DateTimeZone('UTC'));
$cal = IntlCalendar::fromDateTime(new DateTime('2023-03-27 10:00:00', new DateTimeZone('UTC')));

echo "-- More than ten date arguments, top level and nested\n";
$args = ['n' => 1];
$top = $nested = [];
foreach (range(0, 11) as $i) {
    $args["a$i"] = $d;
    $top[] = "{a$i, date,HH:mm}";
    $nested[] = "{n, plural, other{{a$i, date,HH:mm}}}";
}
echo MessageFormatter::formatMessage('en', implode(' ', $top), $args), "\n";
echo MessageFormatter::formatMessage('en', implode(' ', $nested), $args), "\n";

echo "-- select and IntlCalendar\n";
foreach ([
    '{s, select, other{{d, date,HH:mm}}}' => ['d' => $d, 's' => 'x'],
    '{n, plural, other{{c, date,HH:mm}}}' => ['c' => $cal, 'n' => 1],
    '{x} {n, plural, other{{d, date,HH:mm}}}' => ['d' => $d, 'n' => 1, 'x' => 5],
] as $pattern => $args) {
    echo $pattern, ': ', MessageFormatter::formatMessage('en', $pattern, $args), "\n";
}

echo "-- setPattern() after format()\n";
$mf = new MessageFormatter('en', '{d, date,HH:mm}');
echo $mf->format(['d' => $d]), "\n";
$mf->setPattern('{n, plural, other{{d, date,HH:mm}}}');
echo $mf->format(['d' => $d, 'n' => 1]), "\n";

echo "-- clone after format()\n";
$mf = new MessageFormatter('en', '{n, plural, other{{d, date,HH:mm}}}');
echo $mf->format(['d' => $d, 'n' => 1]), "\n";
$clone = clone $mf;
echo $clone->format(['d' => $d, 'n' => 1]), "\n";

echo "-- __construct() called again after format()\n";
$mf = new MessageFormatter('en', '{d, date,HH:mm}');
echo $mf->format(['d' => $d]), "\n";
$mf->__construct('en', '{n, plural, other{{d, date,HH:mm}}}');
echo $mf->format(['d' => $d, 'n' => 1]), "\n";
?>
--EXPECT--
-- More than ten date arguments, top level and nested
19:00 19:00 19:00 19:00 19:00 19:00 19:00 19:00 19:00 19:00 19:00 19:00
19:00 19:00 19:00 19:00 19:00 19:00 19:00 19:00 19:00 19:00 19:00 19:00
-- select and IntlCalendar
{s, select, other{{d, date,HH:mm}}}: 19:00
{n, plural, other{{c, date,HH:mm}}}: 19:00
{x} {n, plural, other{{d, date,HH:mm}}}: 5 19:00
-- setPattern() after format()
19:00
19:00
-- clone after format()
19:00
19:00
-- __construct() called again after format()
19:00
19:00
