FROM node:22-alpine AS painel
WORKDIR /build
COPY scripts/build-frontend.cjs scripts/
COPY css/ css/
COPY js/ js/
COPY index.html .
RUN OMNIAQUA_API_URL=/api node scripts/build-frontend.cjs

FROM node:22-alpine
WORKDIR /app/backend
COPY backend/package*.json ./
RUN npm ci --omit=dev
COPY backend/src/ src/
COPY backend/database/schema.sql database/
COPY backend/scripts/iniciar-nuvem.js scripts/
COPY --from=painel /build/dist /app/dist
ENV NODE_ENV=production PORT=3000
USER node
EXPOSE 3000
CMD ["node", "scripts/iniciar-nuvem.js"]
