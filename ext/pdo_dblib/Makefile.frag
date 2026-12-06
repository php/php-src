$(srcdir)/dblib_sql_parser.c: $(srcdir)/dblib_sql_parser.re
	@(cd $(top_srcdir); \
	if test -f ./dblib_sql_parser.re; then \
		$(RE2C) $(RE2C_FLAGS) -o dblib_sql_parser.c dblib_sql_parser.re; \
	else \
		$(RE2C) $(RE2C_FLAGS) -o ext/pdo_dblib/dblib_sql_parser.c ext/pdo_dblib/dblib_sql_parser.re; \
	fi)
