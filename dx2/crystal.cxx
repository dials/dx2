/**
 * @file crystal.cxx
 * @brief Implementation file for Crystal class.
 */

#include "dx2/crystal.hpp"

Matrix3d Matrix3d_from_gemmi_cb(gemmi::Op cb) {
  std::array<std::array<int, 3>, 3> rot = cb.rot;
  return Matrix3d{{(double)(rot[0][0] / cb.DEN), (double)(rot[1][0] / cb.DEN),
                   (double)(rot[2][0] / cb.DEN)},
                  {(double)(rot[0][1] / cb.DEN), (double)(rot[1][1] / cb.DEN),
                   (double)(rot[2][1] / cb.DEN)},
                  {(double)(rot[0][2] / cb.DEN), (double)(rot[1][2] / cb.DEN),
                   (double)(rot[2][2] / cb.DEN)}};
}

struct BasisVectors {
  Vector3d a;
  Vector3d b;
  Vector3d c;
};

BasisVectors get_real_space_basis(Matrix3d A) {
  Matrix3d Ainv = A.inverse();
  return {
      Vector3d{Ainv(0,0), Ainv(0,1), Ainv(0,2)},
      Vector3d{Ainv(1,0), Ainv(1,1), Ainv(1,2)},
      Vector3d{Ainv(2,0), Ainv(2,1), Ainv(2,2)}
  };
}

void Crystal::init_from_abc(Vector3d a, Vector3d b, Vector3d c) {
  // calculate B matrix, A matrix, set the input cell values
  Matrix3d A{{a[0], a[1], a[2]}, {b[0], b[1], b[2]}, {c[0], c[1], c[2]}};
  A_ = A.inverse();
  double real_space_a = a.norm();
  double real_space_b = b.norm();
  double real_space_c = c.norm();
  double alpha = angle_between_vectors_degrees(b, c);
  double beta = angle_between_vectors_degrees(c, a);
  double gamma = angle_between_vectors_degrees(a, b);
  unit_cell_ = {real_space_a, real_space_b, real_space_c, alpha, beta, gamma};
  gemmi::Mat33 B = unit_cell_.frac.mat;
  B_ << B.a[0][0], B.a[1][0], B.a[2][0], B.a[0][1], B.a[1][1], B.a[2][1],
      B.a[0][2], B.a[1][2],
      B.a[2][2]; // Transpose due to different definition of B form
  U_ = A_ * B_.inverse();
}

Crystal::Crystal(Vector3d a, Vector3d b, Vector3d c,
                 gemmi::SpaceGroup space_group)
    : space_group_(space_group) {
  init_from_abc(a, b, c);
}

Crystal::Crystal(Matrix3d A, gemmi::SpaceGroup space_group)
    : space_group_(space_group), A_(A) {
  // input in reciprocal units
  set_A_matrix(A);
}

Crystal::Crystal(json crystal_data) {
  std::vector<std::string> required_keys = {"real_space_a", "real_space_b",
                                            "real_space_c",
                                            "space_group_hall_symbol"};
  for (const auto &key : required_keys) {
    if (crystal_data.find(key) == crystal_data.end()) {
      throw std::invalid_argument("Key " + key +
                                  " is missing from the input crystal JSON");
    }
  }
  Vector3d rsa{{crystal_data["real_space_a"][0],
                crystal_data["real_space_a"][1],
                crystal_data["real_space_a"][2]}};
  Vector3d rsb{{crystal_data["real_space_b"][0],
                crystal_data["real_space_b"][1],
                crystal_data["real_space_b"][2]}};
  Vector3d rsc{{crystal_data["real_space_c"][0],
                crystal_data["real_space_c"][1],
                crystal_data["real_space_c"][2]}};
  std::string hall_symbol = crystal_data["space_group_hall_symbol"];
  gemmi::GroupOps ops = gemmi::symops_from_hall(hall_symbol.c_str());
  space_group_ = *gemmi::find_spacegroup_by_ops(ops);
  init_from_abc(rsa, rsb, rsc);
}

void Crystal::niggli_reduce() {
  char centering{'P'};
  gemmi::GruberVector gv(unit_cell_, centering, true);
  gv.niggli_reduce();
  unit_cell_ = gv.get_cell(); // The Niggli cell
  gemmi::Op cb = *gv.change_of_basis;

  Matrix3d cb_op = Matrix3d_from_gemmi_cb(cb);
  A_ = A_ * cb_op.inverse();
  gemmi::Mat33 B = unit_cell_.frac.mat;
  B_ << B.a[0][0], B.a[1][0], B.a[2][0], B.a[0][1], B.a[1][1], B.a[2][1],
      B.a[0][2], B.a[1][2],
      B.a[2][2]; // Transpose due to different definition of B form
  U_ = A_ * B_.inverse();
}

void Crystal::set_A_matrix(Matrix3d A) {
  // input in reciprocal units
  A_ = A;
  Matrix3d Areal = A.inverse();
  Vector3d a{Areal(0, 0), Areal(0, 1), Areal(0, 2)};
  Vector3d b{Areal(1, 0), Areal(1, 1), Areal(1, 2)};
  Vector3d c{Areal(2, 0), Areal(2, 1), Areal(2, 2)};
  double real_space_a = a.norm();
  double real_space_b = b.norm();
  double real_space_c = c.norm();
  double alpha = angle_between_vectors_degrees(b, c);
  double beta = angle_between_vectors_degrees(c, a);
  double gamma = angle_between_vectors_degrees(a, b);
  unit_cell_ = {real_space_a, real_space_b, real_space_c, alpha, beta, gamma};
  gemmi::Mat33 B = unit_cell_.frac.mat;
  B_ << B.a[0][0], B.a[1][0], B.a[2][0], B.a[0][1], B.a[1][1], B.a[2][1],
      B.a[0][2], B.a[1][2],
      B.a[2][2]; // Transpose due to different definition of B form
  U_ = A_ * B_.inverse();
}

const gemmi::UnitCell &Crystal::get_unit_cell() const { return unit_cell_; }

const gemmi::SpaceGroup &Crystal::get_space_group() const {
  return space_group_;
}

Matrix3d Crystal::get_A_matrix() const { return A_; }

Matrix3d Crystal::get_B_matrix() const { return B_; }

Matrix3d Crystal::get_U_matrix() const { return U_; }

json Crystal::to_json() const {
  json crystal_data;
  crystal_data["__id__"] = "crystal";
  Matrix3d A_inv = A_.inverse();
  Vector3d rsa{{A_inv(0, 0), A_inv(0, 1), A_inv(0, 2)}};
  Vector3d rsb{{A_inv(1, 0), A_inv(1, 1), A_inv(1, 2)}};
  Vector3d rsc{{A_inv(2, 0), A_inv(2, 1), A_inv(2, 2)}};
  crystal_data["real_space_a"] = rsa;
  crystal_data["real_space_b"] = rsb;
  crystal_data["real_space_c"] = rsc;
  crystal_data["space_group_hall_symbol"] = space_group_.hall;
  return crystal_data;
}


BasisVectors constrain_orthorhombic(BasisVectors basis){
  
  Vector3d ex = basis.a.normalized();
  Vector3d ez = basis.a.cross(basis.b).normalized();
  Vector3d ey = ez.cross(ex);
  
  double la = basis.a.norm();
  double lb = basis.b.norm();
  double lc = basis.c.norm();

  Vector3d a_new = la * ex;
  Vector3d b_new = lb * ey;
  Vector3d c_new = lc * ez;
  return {a_new, b_new, c_new};
}

BasisVectors constrain_tetragonal(BasisVectors basis){
  
  Vector3d ex = basis.a.normalized();
  Vector3d ez = basis.a.cross(basis.b).normalized();
  Vector3d ey = ez.cross(ex);
  
  double ab = 0.5 * (basis.a.norm() + basis.b.norm());
  Vector3d a_new = ab * ex;
  Vector3d b_new = ab * ey;
  Vector3d c_new = basis.c.norm() * ez;
  return {a_new, b_new, c_new};
}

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

BasisVectors constrain_hexagonal(BasisVectors basis){
  Vector3d ex = basis.a.normalized();
  Vector3d ez = basis.a.cross(basis.b).normalized();
  Vector3d ey = ez.cross(ex);

  double ab = 0.5 * (basis.a.norm() +basis. b.norm());
  Vector3d a_new = ab * ex;
  Vector3d b_new = ab * (-0.5 * ex + std::sqrt(3.0)/2.0 * ey);
  Vector3d c_new = basis.c.norm() * ez;
  return {a_new, b_new, c_new};
}

BasisVectors constrain_cubic(const BasisVectors& basis) {
  const Vector3d& a = basis.a;
  const Vector3d& b = basis.b;
  const Vector3d& c = basis.c;

  Vector3d ex = a.normalized();
  Vector3d ez = a.cross(b).normalized();
  Vector3d ey = ez.cross(ex).normalized();

  double abc = (a.norm() + b.norm() + c.norm()) / 3.0;

  return {abc * ex, abc * ey, abc * ez};
}

BasisVectors constrain_monoclinic(const BasisVectors& basis) {
  // Preserve lengths and beta but force:
  //  a orthogonal to b,
  //  c orthogonal to b,
  const Vector3d& a = basis.a;
  const Vector3d& b = basis.b;
  const Vector3d& c = basis.c;

  double la = a.norm();
  double lb = b.norm();
  double lc = c.norm();

  double beta =
      std::acos(
          std::clamp(
              c.normalized().dot(a.normalized()),
              -1.0,
              1.0));

  Vector3d ey = b.normalized();
  Vector3d temp = a - ey * a.dot(ey);
  Vector3d ex = temp.normalized();
  Vector3d ez = ey.cross(ex).normalized();

  Vector3d a_new = la * ex;
  Vector3d c_new = lc * (std::cos(beta) * ex + std::sin(beta) * ez);

  Vector3d b_new = lb * ey;

  return {
      a_new,
      b_new,
      c_new
  };
}

BasisVectors constrain_trigonal(const BasisVectors& basis) {
  const Vector3d& a = basis.a;
  const Vector3d& b = basis.b;
  const Vector3d& c = basis.c;

  double L =
      (a.norm() + b.norm() + c.norm()) / 3.0;

  double alpha =
      angle_between_vectors_radians(b, c);

  double beta =
      angle_between_vectors_radians(c, a);

  double gamma =
      angle_between_vectors_radians(a, b);

  double theta =
      (alpha + beta + gamma) / 3.0;

  double cos_t = std::cos(theta);
  double sin_t = std::sin(theta);

  Vector3d a_new{L, 0.0, 0.0};

  Vector3d b_new{
      L * cos_t,
      L * sin_t,
      0.0};

  double cx = L * cos_t;

  double cy =
      L * (cos_t - cos_t * cos_t) / sin_t;

  double cz =
      std::sqrt(
          std::max(
              0.0,
              L * L - cx * cx - cy * cy));

  Vector3d c_new{cx, cy, cz};

  return {
      a_new,
      b_new,
      c_new
  };
}

void Crystal::apply_lattice_constraints(){
  //BasisVectors basis = get_real_space_basis(A_);
  //BasisVectors constrained;
  gemmi::UnitCell constrained;
  gemmi::Mat33 frac;
  switch (space_group_.crystal_system()) {

    /*case gemmi::CrystalSystem::Orthorhombic:
      constrained = constrain_orthorhombic(basis);
      break;

    case gemmi::CrystalSystem::Tetragonal:
      constrained = constrain_tetragonal(basis);
      break;*/

    case gemmi::CrystalSystem::Hexagonal:
      constrained = constrain_hexagonal_cell(get_unit_cell());
      frac = constrained.frac.mat;
      B_ << frac.a[0][0], frac.a[1][0], frac.a[2][0],
        frac.a[0][1], frac.a[1][1], frac.a[2][1],
        frac.a[0][2], frac.a[1][2], frac.a[2][2];
      A_ = U_ * B_;
      break;

    case gemmi::CrystalSystem::Tetragonal:
      constrained = constrain_tetragonal_cell(get_unit_cell());
      frac = constrained.frac.mat;
      B_ << frac.a[0][0], frac.a[1][0], frac.a[2][0],
        frac.a[0][1], frac.a[1][1], frac.a[2][1],
        frac.a[0][2], frac.a[1][2], frac.a[2][2];
      A_ = U_ * B_;
      break;

    /*case gemmi::CrystalSystem::Cubic:
      constrained = constrain_cubic(basis);
      break;

    case gemmi::CrystalSystem::Trigonal:
      constrained = constrain_trigonal(basis);
      break;

    case gemmi::CrystalSystem::Monoclinic:
      constrained = constrain_monoclinic(basis);
      break;*/

    default:
      A_ = U_ * B_;
      //constrained = basis;
  }

  //return Crystal(constrained.a, constrained.b, constrained.c, space_group_);
}