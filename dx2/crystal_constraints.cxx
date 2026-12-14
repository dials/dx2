#include "dx2/crystal_constraints.hpp"

gemmi::UnitCell constrain_hexagonal_cell(gemmi::UnitCell cell){
  double ab = 0.5 * (cell.a + cell.b);

  gemmi::UnitCell constrained(
      ab,
      ab,
      cell.c,
      90.0,
      90.0,
      120.0);
  return constrained;
}

gemmi::UnitCell constrain_tetragonal_cell(gemmi::UnitCell cell){
  double ab = 0.5 * (cell.a + cell.b);

  gemmi::UnitCell constrained(
      ab,
      ab,
      cell.c,
      90.0,
      90.0,
      90.0);
  return constrained;
}

gemmi::UnitCell constrain_orthorhombic_cell(gemmi::UnitCell cell){

  gemmi::UnitCell constrained(
      cell.a,
      cell.b,
      cell.c,
      90.0,
      90.0,
      90.0);
  return constrained;
}

gemmi::UnitCell constrain_cubic_cell(gemmi::UnitCell cell){
  double a = (cell.a + cell.b + cell.c) / 3.0;

  gemmi::UnitCell constrained(
      a,
      a,
      a,
      90.0,
      90.0,
      90.0);
  return constrained;
}

gemmi::UnitCell constrain_monoclinic_cell(gemmi::UnitCell cell) {

  gemmi::UnitCell constrained(
      cell.a,
      cell.b,
      cell.c,
      90.0,
      cell.beta,
      90.0);

  return constrained;
}

gemmi::UnitCell constrain_trigonal_cell(gemmi::UnitCell cell){
    double a = (cell.a + cell.b + cell.c) / 3.0;
    double theta = (cell.alpha + cell.beta + cell.gamma) / 3.0;
    double theta_deg = theta * 180.0 / M_PI;

    gemmi::UnitCell constrained(
      a,
      a,
      a,
      theta_deg,
      theta_deg,
      theta_deg);
  return constrained;
}
