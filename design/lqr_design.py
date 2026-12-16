import numpy as np
from scipy.linalg import solve_continuous_are

g = 9.81
m = 0.20619     # body mass (kg): 311.14 g total minus the 104.95 g cart
M = 0.10495     # cart mass: wheels + whole bottom section, weighed together (kg)
l = 0.04        # wheel axle to body center of mass (m)
I = 0.0005      # body inertia about its own center of mass (kg m^2)
r = 0.033655    # wheel radius (m), 2.65 in diameter / 2, same as WHEEL_RADIUS in config.h
V = 7.4         # battery voltage (V)
R_m = 7.5       # motor winding resistance (ohm), measured
kt = 0.01       # motor torque constant (N m / A), at the output shaft
ke = 0.01       # back-EMF constant (V s / rad), at the output shaft


J = I + m * l ** 2
p = (M + m) * J - (m * l) ** 2


A = np.array([
    [0, 1, 0, 0],
    [0, 0, -(m**2) * g * l**2 / p, 0],
    [0, 0, 0, 1],
    [0, 0, m * g * l * (M + m) / p, 0],
])
Bf = np.array([[0], [J / p], [0], [-m * l / p]])

a = 2 * kt * V / (R_m * r)
c = 2 * kt * ke / (R_m * r**2)

A = A + Bf @ np.array([[0,-c,0,0]])
B = Bf * a


Q = np.diag([1, 1, 10, 1])
R = np.array([[1]])

P = solve_continuous_are(A, B, Q, R)
K = np.linalg.inv(R) @ B.T @ P
print("K =", K)
print("Open-loop poles:  ", np.linalg.eigvals(A))
print("Closed-loop poles:", np.linalg.eigvals(A - B @ K))
