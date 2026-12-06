--TEST--
GH-26085 (NULL dereference in upload progress when session.serialize_handler is invalid)
--CREDITS--
br1p4v3s1
--INI--
file_uploads=1
session.save_path=
session.name=PHPSESSID
session.serialize_handler=bogus
session.use_strict_mode=0
session.use_cookies=1
session.upload_progress.enabled=1
session.upload_progress.cleanup=0
session.upload_progress.prefix=upload_progress_
session.upload_progress.name=PHP_SESSION_UPLOAD_PROGRESS
session.upload_progress.freq=1%
session.save_handler=files
--EXTENSIONS--
session
--SKIPIF--
<?php include('skipif.inc'); ?>
--COOKIE--
PHPSESSID=gh26085
--POST_RAW--
Content-Type: multipart/form-data; boundary=---------------------------20896060251896012921717172737
-----------------------------20896060251896012921717172737
Content-Disposition: form-data; name="PHP_SESSION_UPLOAD_PROGRESS"

gh26085.php
-----------------------------20896060251896012921717172737
Content-Disposition: form-data; name="file1"; filename="file1.txt"

1
-----------------------------20896060251896012921717172737--
--FILE--
<?php
echo "Done\n";
?>
--EXPECT--
Warning: PHP Request Startup: No session serializer chosen - failed to initialize session in Unknown on line 0

Warning: PHP Request Startup: No session serializer chosen - failed to initialize session in Unknown on line 0
Done
