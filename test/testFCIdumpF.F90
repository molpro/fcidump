PROGRAM testFCIdumpF
  USE FCIdumpF
  IMPLICIT NONE
  CHARACTER(*), PARAMETER :: filename = 'testFCIdumpF.fcidump'
  CHARACTER(16) :: value
  CHARACTER(3) :: truncated
  INTEGER :: symmetries(2), i, j, k, l, type
  DOUBLE PRECISION :: ecore(1), integral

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

  ! round trip through a file
  CALL FCIdumpFAddParameterS('TITLE', 'two words')
  CALL FCIdumpFAddParameterI('NORB', [2])
  CALL FCIdumpFAddParameterI('ORBSYM', [1, 2])
  CALL FCIdumpFAddParameterF('ECORE', [1.5d0])
  IF (.NOT. FCIdumpFWrite(filename)) ERROR STOP 'write failed'
  CALL FCIdumpFWriteIntegral(2, 1, 0, 0, 0.25d0)
  CALL check_namelist

  CALL FCIdumpFInitialise(filename)
  CALL FCIdumpFParameterI('ORBSYM', symmetries)
  IF (ANY(symmetries .NE. [1, 2])) ERROR STOP 'integer parameter'
  CALL FCIdumpFParameterF('ECORE', ecore)
  IF (ecore(1) .NE. 1.5d0) ERROR STOP 'real parameter'
  CALL FCIdumpFParameterS('TITLE', value)
  IF (value .NE. 'two words') ERROR STOP 'string parameter'
  CALL FCIdumpFRewind
  type = FCIdumpFNextIntegral(i, j, k, l, integral)
  IF (i .NE. 2 .OR. j .NE. 1 .OR. k .NE. 0 .OR. l .NE. 0 .OR. integral .NE. 0.25d0) ERROR STOP 'integral'
  IF (FCIdumpFNextIntegral(i, j, k, l, integral) .NE. 6) ERROR STOP 'end of file'
  OPEN(newunit=i, file=filename, status='old')
  CLOSE(i, status='delete')

CONTAINS

  ! the header must be readable as a Fortran namelist
  SUBROUTINE check_namelist
    CHARACTER(32) :: title
    INTEGER :: norb, orbsym(2), unit, status
    DOUBLE PRECISION :: ecore
    NAMELIST /FCI/ title, norb, orbsym, ecore
    OPEN(newunit=unit, file=filename, status='old')
    READ(unit, nml=FCI, iostat=status)
    CLOSE(unit)
    IF (status .NE. 0) ERROR STOP 'namelist read failed'
    IF (title .NE. 'two words' .OR. norb .NE. 2) ERROR STOP 'namelist values'
  END SUBROUTINE check_namelist
END PROGRAM testFCIdumpF
