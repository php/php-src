--TEST--
MessageFormatter::parse() and parseMessage() use PHP's default time zone
--EXTENSIONS--
intl
--INI--
date.timezone=Asia/Tokyo
--ENV--
TZ=UTC
--FILE--
<?php
$pattern = '{0, date,yyyy-MM-dd HH:mm}';

$mf = new MessageFormatter('en', $pattern);
var_dump($mf->parse('2023-03-27 19:00')[0]);
$mf->format([new DateTimeImmutable('2023-03-27 10:00:00', new DateTimeZone('UTC'))]);
var_dump($mf->parse('2023-03-27 19:00')[0]);
var_dump(MessageFormatter::parseMessage('en', $pattern, '2023-03-27 19:00')[0]);
var_dump(msgfmt_parse_message('en', $pattern, '2023-03-27 19:00')[0]);

echo "parse() does not change the time zone of a later format():\n";
$mf = new MessageFormatter('en', '{0,time,HH:mm}');
var_dump($mf->parse('invalid'));
var_dump($mf->parse('10:00')[0]);
date_default_timezone_set('UTC');
echo $mf->format([0]), "\n";
var_dump($mf->parse('10:00')[0]);
?>
--EXPECT--
float(1679911200)
float(1679911200)
float(1679911200)
float(1679911200)
parse() does not change the time zone of a later format():
bool(false)
float(3600)
00:00
float(36000)
