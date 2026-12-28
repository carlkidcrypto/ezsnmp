Session Python Module
=====================

.. automodule:: ezsnmp.session
   :no-index:

.. autoclass:: ezsnmp.session.Session
    :members:
    :undoc-members:
    :show-inheritance:
    :special-members: __init__

Net-SNMP CLI Options Mapping
----------------------------

``Session`` keyword parameters (and C++ ``SessionOptions`` fields) map directly
to Net-SNMP CLI flags documented by ``snmpget --help``, ``snmpwalk --help``,
``snmpbulkget --help``, and ``snmpbulkwalk --help``.

Output Options (``-O OUTOPTS``)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 12 42 46

   * - CLI Flag
     - Net-SNMP ``--help`` Description
     - ``Session`` / ``SessionOptions`` Parameter
   * - ``-O 0``
     - print leading 0 for single-digit hex characters
     - ``print_leading_zero_for_hex``
   * - ``-O a``
     - print all strings in ascii format
     - ``print_ascii_strings``
   * - ``-O b``
     - do not break OID indexes down
     - ``dont_break_oid_indexes_down``
   * - ``-O e``
     - print enums numerically
     - ``print_enums_numerically``
   * - ``-O E``
     - escape quotes in string indices
     - ``escape_quotes_in_string_indices``
   * - ``-O f``
     - print full OIDs on output
     - ``print_full_oids``
   * - ``-O n``
     - print OIDs numerically
     - ``print_oids_numerically``
   * - ``-O p``
     - display floating point values with specified PRECISION
     - ``display_float_precision``
   * - ``-O s``
     - print only last symbolic element of OID
     - ``print_only_last_symbolic_element_of_oid``
   * - ``-O S``
     - print MIB module-id plus last element
     - ``print_mib_module_id_plus_last_element``
   * - ``-O t``
     - print timeticks unparsed as numeric integers
     - ``print_timeticks_numerically``
   * - ``-O T``
     - print human-readable text along with hex strings
     - ``print_text_along_with_hex_strings``
   * - ``-O u``
     - print OIDs using UCD-style prefix suppression
     - ``print_oids_ucd_style``
   * - ``-O U``
     - don't print units
     - ``dont_print_units``
   * - ``-O x``
     - print all strings in hex format
     - ``print_hex_strings``
   * - ``-O X``
     - extended index format
     - ``extended_index_format``

Input Options (``-I INOPTS``)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 12 42 46

   * - CLI Flag
     - Net-SNMP ``--help`` Description
     - ``Session`` / ``SessionOptions`` Parameter
   * - ``-I b``
     - do best/regex matching to find a MIB node
     - ``do_regex_matching_for_mib_node``
   * - ``-I h``
     - don't apply DISPLAY-HINTs
     - ``dont_apply_display_hints``
   * - ``-I r``
     - do not check values for range/type legality
     - ``dont_check_values_for_range``
   * - ``-I R``
     - do random access to OID labels
     - ``do_random_access_to_oid_labels``
   * - ``-I u``
     - top-level OIDs must have '.' prefix (UCD-style)
     - ``top_level_oids_must_have_dot_prefix``
   * - ``-I s``
     - Append all textual OIDs with SUFFIX before parsing
     - ``append_oid_suffix``
   * - ``-I S``
     - Prepend all textual OIDs with PREFIX before parsing
     - ``prepend_oid_prefix``

Application Options (``-C APPOPTS``)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 14 42 44

   * - CLI Flag
     - Net-SNMP ``--help`` Description
     - ``Session`` / ``SessionOptions`` Parameter
   * - ``-C c``
     - do not check returned OIDs are increasing
     - ``dont_check_returned_oids_are_increasing``
   * - ``-C E {OID}``
     - End the walk at the specified OID
     - ``end_walk_at_oid``
   * - ``-C f``
     - do not fix errors and retry the request
     - ``dont_fix_errors_and_retry``
   * - ``-C i``
     - include given OID in the search range
     - ``include_given_oid_in_search_range``
   * - ``-C I``
     - don't include the given OID, even if no results are returned
     - ``dont_include_given_oid``
   * - ``-C n<NUM>``
     - set non-repeaters to <NUM>
     - ``set_non_repeaters_to_num``
   * - ``-C r<NUM>``
     - set max-repeaters to <NUM>
     - ``set_max_repeaters_to_num``

MIB Parser Options (``-P MIBOPTS``)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 14 42 44

   * - CLI Flag
     - Net-SNMP ``--help`` Description
     - ``Session`` / ``SessionOptions`` Parameter
   * - ``-P u``
     - allow the use of underlines in MIB symbols
     - ``allow_underlines_in_mib_symbols``
   * - ``-P c``
     - disallow the use of ``--`` to terminate comments
     - ``disallow_double_dash_to_terminate_comments``
   * - ``-P R``
     - replace MIB symbols from latest module
     - ``replace_mib_symbols_from_latest_module``

Transport Options (``-s``, ``-T``)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 14 42 44

   * - CLI Flag
     - Net-SNMP Description
     - ``Session`` / ``SessionOptions`` Parameter
   * - ``-s <LOCALNAME>``
     - local source address or interface (``session->localname``)
     - ``local_address``
   * - ``-T <NAME=VALUE>``
     - transport configuration ``NAME=VALUE`` pair(s) (repeatable)
     - ``transport_configuration``

Grouped Options API (``Session.from_options``)
----------------------------------------------

For sessions that configure many Net-SNMP options, :meth:`Session.from_options`
accepts either a :class:`~ezsnmp.SessionOptions` struct or logical option
groups (``connection``, ``auth``, ``mib``, ``output``, ``input_options``,
``app``) while keeping ``Session(**kwargs)`` 100% backwards-compatible:

.. code-block:: python

   from ezsnmp import Session

   with Session.from_options(
       connection={"hostname": "localhost", "port_number": 11161, "version": 2},
       auth={"community": "public"},
       output={"print_oids_numerically": True, "dont_print_units": True},
       app={"set_max_repeaters_to_num": 20},
   ) as session:
       results = session.get("sysDescr.0")
