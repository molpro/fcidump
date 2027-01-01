PROGRAM testFCIdumpF
  USE FCIdumpF
  IMPLICIT NONE
  CHARACTER(16) :: value
  CHARACTER(3) :: truncated
  CALL FCIdumpFInitialise('')
  CALL FCIdumpFAddParameterS('TITLE', 'water')
  value = 'a longer default'
  CALL FCIdumpFParameterS('TITLE', value)
  IF (value .NE. 'water') ERROR STOP 'string parameter not returned'
  value = 'default'
  CALL FCIdumpFParameterS('ABSENT', value)
  IF (value .NE. 'default') ERROR STOP 'default not preserved'
  CALL FCIdumpFParameterS('TITLE', truncated)
  IF (truncated .NE. 'wat') ERROR STOP 'string parameter not truncated'
END PROGRAM testFCIdumpF
