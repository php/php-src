--TEST--
mail.log entries stay on one line when the recipient or subject is folded
--INI--
sendmail_path={MAIL:mail_crlf.out}
mail.log=mail_crlf.log
--FILE--
<?php
$logfile = ini_get("mail.log");
if (file_exists($logfile)) {
    unlink($logfile);
}
var_dump(mail("a@example.com,\r\n b@example.com", "first\r\n second", "body"));
var_dump(mail("a@example.com", "first\r\n second", "body", "From: x@example.com"));
foreach (file($logfile) as $line) {
    echo preg_replace('/^\[[^]]+\] mail\(\) on \[[^]]+\]: /', '', $line);
}
?>
--CLEAN--
<?php
@unlink("mail_crlf.log");
@unlink("mail_crlf.out");
?>
--EXPECT--
bool(true)
bool(true)
To: a@example.com,   b@example.com -- Headers:  -- Subject: first   second
To: a@example.com -- Headers: From: x@example.com -- Subject: first   second
