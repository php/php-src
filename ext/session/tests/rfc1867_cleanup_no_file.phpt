--TEST--
session rfc1867: cleanup does not send a session cookie when no file is uploaded
--EXTENSIONS--
session
--SKIPIF--
<?php include('skipif.inc'); ?>
--INI--
file_uploads=1
session.save_path=
session.name=PHPSESSID
session.use_strict_mode=0
session.use_cookies=1
session.upload_progress.enabled=1
session.upload_progress.cleanup=1
session.upload_progress.prefix=upload_progress_
session.upload_progress.name=PHP_SESSION_UPLOAD_PROGRESS
--COOKIE--
PHPSESSID=rfc1867-no-file
--POST_RAW--
Content-Type: multipart/form-data; boundary=---------------------------20896060251896012921717172737
-----------------------------20896060251896012921717172737
Content-Disposition: form-data; name="PHP_SESSION_UPLOAD_PROGRESS"

key
-----------------------------20896060251896012921717172737--
--FILE--
<?php
var_dump(preg_grep('/^Set-Cookie:/i', headers_list()));
?>
--EXPECT--
array(0) {
}
